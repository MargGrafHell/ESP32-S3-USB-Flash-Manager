#!/usr/bin/env python3
"""Build and run actual project header against simulated Arduino/USB/FS/Wire APIs."""
import json
import pathlib
import subprocess
import tempfile
root = pathlib.Path(__file__).resolve().parents[1]
headers = [root / "src/USB_File_Manager", root / "examples/LM75_USB_Logger"]
assert (headers[0]/"USB_Flash_Manager.h").read_bytes() == (headers[1]/"USB_Flash_Manager.h").read_bytes()
with tempfile.TemporaryDirectory() as tmp:
    for variant, directory in enumerate(headers):
        exe=pathlib.Path(tmp)/f"test{variant}"
        subprocess.run(["g++","-std=c++17","-Wall","-Wextra","-Werror",
                        f"-DUSBFM_LM75={variant}","-I",str(root/"tests/mock"),
                        "-I",str(directory),str(root/"tests/host_test.cpp"),"-o",str(exe)],check=True)
        result=subprocess.run([str(exe)],capture_output=True,check=True,text=True)
        records=[json.loads(line) for line in result.stdout.splitlines()]
        chunks=[r for r in records if r.get("encoding")=="hex"]
        assert b"".join(bytes.fromhex(r["data"]) for r in chunks)==b"Hello ESP32\r\nSecond line\r\n"+bytes(range(100))
        assert [r["offset"] for r in chunks]==[0,0,32,64,96]
        assert all(len(r["data"])<=64 for r in chunks)
        samples=[r for r in records if r.get("name")=="SAMPLE_SAVED"]
        assert samples and samples[0]["sample"]==1
        assert samples[0]["temperature_c" if variant else "value"]==(28.5 if variant else 1)
        print(f"PASS variant={variant}, {len(records)} valid JSON Lines, exact payload, API and mount assertions")
