import os
import re
import subprocess

Import("env")

PROTOCOL_NAME_MAP = {
    "PROTOCOL_ID_MFP2": "myFP2",
    "PROTOCOL_ID_ONFOCUS": "OnFocus",
    "PROTOCOL_ID_MOONLITE": "MoonLite",
    "1": "myFP2",
    "2": "OnFocus",
    "3": "MoonLite",
}


def detect_protocol_name(project_dir):
    config_path = os.path.join(project_dir, "include", "user_config.h")
    if not os.path.isfile(config_path):
        return "unknown"
    with open(config_path, "r", encoding="utf-8", errors="ignore") as f:
        for raw_line in f:
            line = raw_line.split("//", 1)[0].strip()
            match = re.match(
                r"^#define\s+USER_PROTOCOL\s+(PROTOCOL_ID_MFP2|PROTOCOL_ID_ONFOCUS|PROTOCOL_ID_MOONLITE|[123])\b",
                line,
            )
            if match:
                return PROTOCOL_NAME_MAP.get(match.group(1), "unknown")
    return "unknown"


def merge_firmware(source, target, env):
    platform = env.PioPlatform()
    build_dir = env.subst("$BUILD_DIR")
    project_dir = env.subst("$PROJECT_DIR")
    progname = env.subst("${PROGNAME}")

    esptool_dir = platform.get_package_dir("tool-esptoolpy")
    framework_dir = platform.get_package_dir("framework-arduinoespressif32")
    if not esptool_dir or not framework_dir:
        print("merge_firmware: tool-esptoolpy or framework-arduinoespressif32 not found, skipping.")
        return

    esptool_py = os.path.join(esptool_dir, "esptool.py")
    bootloader_bin = os.path.join(build_dir, "bootloader.bin")
    partitions_bin = os.path.join(build_dir, "partitions.bin")
    boot_app0_bin = os.path.join(framework_dir, "tools", "partitions", "boot_app0.bin")
    firmware_bin = os.path.join(build_dir, f"{progname}.bin")

    for path in (esptool_py, bootloader_bin, partitions_bin, boot_app0_bin, firmware_bin):
        if not os.path.isfile(path):
            print(f"merge_firmware: missing {path}, skipping merge.")
            return

    proto_name = detect_protocol_name(project_dir)
    release_dir = os.path.join(project_dir, "release")
    os.makedirs(release_dir, exist_ok=True)
    merged_bin = os.path.join(release_dir, f"ESPEAF_ESP32C3_{proto_name}_merged.bin")

    raw_flash_mode = env.BoardConfig().get("build.flash_mode", "dio")
    # Match PlatformIO espressif32 _get_board_flash_mode(): ESP32-C3 bootloader uses DIO
    flash_mode = "dio" if raw_flash_mode in ("qio", "qout") else raw_flash_mode
    python_exe = env.subst("$PYTHONEXE")

    cmd = [
        python_exe,
        esptool_py,
        "--chip", "esp32c3",
        "merge_bin",
        "-o", merged_bin,
        "--flash_mode", flash_mode,
        "--flash_freq", "80m",
        "--flash_size", "4MB",
        "0x0", bootloader_bin,
        "0x8000", partitions_bin,
        "0xe000", boot_app0_bin,
        "0x10000", firmware_bin,
    ]

    print(f"merge_firmware: generating {merged_bin} ...")
    result = subprocess.run(cmd, check=False)
    if result.returncode == 0:
        size_kb = os.path.getsize(merged_bin) / 1024.0
        print(f"merge_firmware: created {merged_bin} ({size_kb:.1f} KB)")
    else:
        print(f"merge_firmware: esptool failed with exit code {result.returncode}")


env.AddPostAction("$BUILD_DIR/${PROGNAME}.bin", merge_firmware)
