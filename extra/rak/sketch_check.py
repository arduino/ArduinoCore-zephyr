# Copyright (c) 2026 RAKwireless Technology Limited
# Author: sercan.erat@rakwireless.com
# SPDX-License-Identifier: Apache-2.0

"""Compile every sketch in sketch/ with arduino-cli.

Usage:
    west rak-sketch-check                       # compile all sketches
    west rak-sketch-check -v                    # verbose compiler output
    west rak-sketch-check -b rak4631            # pick another board
    west rak-sketch-check --baseboard rak19007  # pick a WisBlock base board

Each directory under sketch/ (at any depth, e.g. sketch/rzi/<name>)
that holds a <name>.ino file is compiled with 'arduino-cli compile
-b rak:zephyr:<board>' against the loader last built for that board,
with or without the rui-api snippet. The base
board is passed as the 'rak_baseboard' board option (menu.rak_baseboard in
boards.txt), which selects the WISBLOCK_BASE_* macro the sketches use.

A sketch that needs a certain board or loader has a sample.yaml with
Twister's 'platform_allow', such as rak4631/nrf52840, and 'filter', such
as CONFIG_RAK_RUI_API. It is skipped if the board is not listed or the
Kconfig of the loader does not match.
"""

import subprocess
import sys
from pathlib import Path

import yaml
from west import log
from west.util import west_topdir

sys.path.insert(0, str(Path(__file__).resolve().parent))
# Twister's parser, so that the filters have the same syntax as in Zephyr
sys.path.insert(0, f"{west_topdir()}/zephyr/scripts/pylib/twister")
import expr_parser
import rak_utils as utils

DEFAULT_BOARD = "rak4631"

SKETCH_DIR = utils.REPO_ROOT / "sketch"


class SketchCheck(utils.CheckCommand):
    def __init__(self):
        super().__init__(
            "rak-sketch-check",
            "compile the sketches in sketch/ (arduino-cli)",
            "Compiles every sketch under sketch/ with arduino-cli "
            "against a previously built loader.",
        )

    def do_add_parser(self, parser_adder):
        parser = super().do_add_parser(parser_adder)
        parser.add_argument(
            "-b",
            "--board",
            default=DEFAULT_BOARD,
            help=f"board name from boards.local.txt (default: {DEFAULT_BOARD})",
        )
        parser.add_argument(
            "--baseboard",
            metavar="NAME",
            help="WisBlock base board passed as 'rak_baseboard' board option "
            "(e.g. rak19007); default: the board's first menu entry",
        )
        return parser

    def do_run(self, args, unknown_args):
        variant = utils.board_property(args.board, "build.variant")
        target = utils.board_property(args.board, "build.zephyr_target")
        if not variant or not target:
            log.die(f"Board '{args.board}' not found in boards.txt / boards.local.txt")

        options = []
        if args.baseboard:
            options += ["--board-options", f"rak_baseboard={args.baseboard}"]

        edk = utils.REPO_ROOT / "variants" / variant / "llext-edk"
        if not edk.is_dir():
            log.die(
                f"No llext-edk for variant '{variant}'. "
                "Build the loader first: ./extra/build.sh <target>"
            )

        config_file = utils.REPO_ROOT / "firmwares" / variant / "loader.config"
        if not config_file.is_file():
            log.die(
                f"No loader.config for variant '{variant}'. "
                "Build the loader first: ./extra/build.sh <target>"
            )
        config = _read_config(config_file)

        sketches = []
        for sketch in _find_sketches():
            if _is_allowed(sketch, target, config):
                sketches.append(sketch)
            else:
                name = sketch.relative_to(SKETCH_DIR).as_posix()
                log.inf(
                    f"Skipping {name}: its sample.yaml excludes this board or loader"
                )
        if not sketches:
            log.wrn("No sketches found in sketch/, nothing to compile.")
            return

        fqbn = f"rak:zephyr:{args.board}"
        suffix = f" (baseboard={args.baseboard})" if args.baseboard else ""
        log.inf(f"Compiling {len(sketches)} sketch(es) for {fqbn}{suffix}...")

        failed = []
        for sketch in sketches:
            name = sketch.relative_to(SKETCH_DIR).as_posix()
            log.inf(f"--- {name} ---")
            cmd = ["arduino-cli", "compile", "-b", fqbn, *options, str(sketch)]
            if args.verbose:
                cmd.append("-v")
            try:
                result = subprocess.run(cmd, cwd=utils.REPO_ROOT, check=False)
            except FileNotFoundError:
                log.err("arduino-cli not found. Please install it.")
                log.die(utils.MSG_ERR)
            if result.returncode != 0:
                log.err(f"Compilation failed: {name}")
                failed.append(name)

        log.inf(
            f"Compiled {len(sketches)} sketch(es): "
            f"{len(sketches) - len(failed)} passed, {len(failed)} failed"
        )
        if failed:
            log.die(utils.MSG_ERR)
        log.inf(utils.MSG_SUCCESS)


def _find_sketches():
    """Directories under sketch/ holding a .ino file named after them."""
    if not SKETCH_DIR.is_dir():
        return []
    return sorted(
        p.parent for p in SKETCH_DIR.rglob("*.ino") if p.stem == p.parent.name
    )


def _read_config(file):
    """Kconfig values of a .config file, such as {"CONFIG_LLEXT": "y"}."""
    config = {}
    for line in file.read_text().splitlines():
        name, sep, value = line.partition("=")
        if sep and name.startswith("CONFIG_"):
            config[name] = value.strip('"')
    return config


def _is_allowed(sketch, target, config):
    """True if a test in the sketch's sample.yaml allows the board and loader.

    A sketch without a sample.yaml is always allowed, and so is a test
    without the key in question.
    """
    file = sketch / "sample.yaml"
    if not file.is_file():
        return True

    for test in yaml.safe_load(file.read_text())["tests"].values():
        boards = test.get("platform_allow", [target])
        if isinstance(boards, str):
            boards = boards.split()
        if target in boards and (
            "filter" not in test or expr_parser.parse(test["filter"], config, None)
        ):
            return True
    return False
