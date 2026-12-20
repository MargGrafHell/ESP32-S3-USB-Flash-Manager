"""Compatibility entrypoint: run the current combined host regression tests."""
import runpy
from pathlib import Path
runpy.run_path(str(Path(__file__).with_name("run_host_tests.py")), run_name="__main__")
