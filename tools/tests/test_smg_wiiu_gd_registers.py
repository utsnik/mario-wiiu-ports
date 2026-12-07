#!/usr/bin/env python3
"""Compare the repaired GD display-list writes with the host GX API state."""

from pathlib import Path
import subprocess
import sys
import tempfile


ROOT = Path(__file__).resolve().parents[2]
SOURCE = Path(__file__).with_name("smg_wiiu_gd_register_host.cpp")


def main() -> int:
    with tempfile.TemporaryDirectory(prefix="smg-gd-registers-") as directory:
        executable = Path(directory) / "gd_register_host"
        common = [
            "-D__WIIU__", "-DPORT_GAME_SMG", "-DSMS_GX_HOST_STREAM_TEST",
            "-ffp-contract=off", "-ffunction-sections", "-fdata-sections", "-fcommon",
            "-include", str(ROOT / "platform/gx/src/gd_host_prefix.h"),
            "-I", str(ROOT / "platform/gx/src"),
            "-I", str(ROOT / "platform/gx/include"),
            "-I", str(ROOT / "platform/gx/port_include"),
            "-I", str(ROOT / "src/port_include"),
            "-I", str(ROOT / "decomp/include"),
            "-I", str(ROOT / "decomp/libs/dolphin/include"),
            "-I", str(ROOT / "src"),
            "-I", str(ROOT), "-I", str(ROOT / "platform"),
        ]
        gd_bundle = Path(directory) / "gd_bundle.c"
        gd_bundle.write_text(
            "\n".join(
                f'#include "{ROOT / "decomp/libs/dolphin/src/gd" / source}"'
                for source in ("GDBase.c", "GDGeometry.c", "GDLight.c", "GDPixel.c", "GDTev.c")
            ) + f'\n#include "{ROOT / "games/smg/platform/wiiu/galaxy_gd.c"}"\n',
            encoding="utf-8",
        )
        gd_object = Path(directory) / "gd_bundle.o"
        build = subprocess.run(
            ["cc", "-std=gnu11", "-w", *common, "-c", str(gd_bundle), "-o", str(gd_object)],
            capture_output=True, text=True)
        if build.returncode:
            print("gd-registers: FAIL (GD compile)\n" + build.stderr)
            return 1
        command = [
            "g++", "-std=gnu++11", "-Wall", "-Wextra",
            *common,
            str(SOURCE),
            str(ROOT / "platform/gx/src/gx_api.cpp"),
            str(ROOT / "platform/gx/src/gx_fifo.cpp"),
            str(ROOT / "platform/gx/src/gx_vert.cpp"),
            str(gd_object),
            "-Wl,--gc-sections", "-Wl,--allow-multiple-definition", "-o", str(executable),
        ]
        build = subprocess.run(command, capture_output=True, text=True)
        if build.returncode:
            print("gd-registers: FAIL (compile)\n" + build.stderr)
            return 1
        run = subprocess.run([str(executable)], capture_output=True, text=True)
        print((run.stdout + run.stderr).strip())
        return run.returncode


if __name__ == "__main__":
    sys.exit(main())
