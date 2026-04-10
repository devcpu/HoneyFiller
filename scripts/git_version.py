"""
@file git_version.py
@brief PlatformIO extra_script (pre:) to inject Git version info as build flags.

Provides -DGIT_TAG, -DGIT_HASH, and -DBUILD_TIMESTAMP at compile time.
Must be referenced in platformio.ini as:
    extra_scripts = pre:scripts/git_version.py
"""

import subprocess
import datetime

Import("env")  # noqa: F821 — SCons injects this when loaded as extra_script


def get_git_info():
    """Retrieve current Git tag and short hash."""
    try:
        tag = subprocess.check_output(
            ["git", "describe", "--tags", "--always", "--dirty"],
            stderr=subprocess.DEVNULL
        ).decode().strip()
    except Exception:
        tag = "unknown"

    try:
        git_hash = subprocess.check_output(
            ["git", "rev-parse", "--short", "HEAD"],
            stderr=subprocess.DEVNULL
        ).decode().strip()
    except Exception:
        git_hash = "unknown"

    return tag, git_hash


tag, git_hash = get_git_info()
timestamp = datetime.datetime.now().strftime("%Y-%m-%d %H:%M:%S")

env.Append(CPPDEFINES=[
    ("GIT_TAG", env.StringifyMacro(tag)),
    ("GIT_HASH", env.StringifyMacro(git_hash)),
    ("BUILD_TIMESTAMP", env.StringifyMacro(timestamp)),
])
