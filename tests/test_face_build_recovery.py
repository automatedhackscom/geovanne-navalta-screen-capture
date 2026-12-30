"""Portable mock integration for the actual Bash build flow.
Does not compile OpenCV, run Windows CMD or validate real model inference.
"""
from pathlib import Path
import os
import subprocess
import tempfile

source = Path(__file__).resolve().parents[1]
script = (source / "scripts/build_face_engine.sh").read_text()
fake_pkg = """#!/usr/bin/env python3
import os, sys
a=sys.argv[1:]; available=os.environ["FAKE_OPENCV"].split(",")
if a[0]=="--version": print("mock pkgconf"); sys.exit()
if a[0]=="--list-all": print("mock packages",available); sys.exit()
if a[0]=="--exists": sys.exit(0 if a[1] in available else 1)
if a[-1] not in available: sys.exit(1)
if a[0]=="--modversion": print("5.1.0" if a[1]=="opencv5" else "4.13.0")
elif a[0].startswith("--variable"): print("/fake")
elif a[0]=="--cflags": print('-I/fake/include -I"/include with spaces"')
elif a[0]=="--libs": print("-L/fake/lib -lopencv_core")
"""
fake_cxx = """#!/usr/bin/env python3
import os, sys
from pathlib import Path
a=sys.argv[1:]
if a==["--version"]: print("mock g++ 16.2"); sys.exit()
p=Path(a[a.index("-o")+1])
if "-shared" in a:
    assert "-I/include with spaces" in a
    assert "-lopencv_core" in a
    if os.environ.get("FAIL_STAGE")=="compile": print("mock linker failure",file=sys.stderr); sys.exit(7)
    p.write_bytes(b"validated candidate")
else:
    p.write_text('#!/bin/bash\\necho mock smoke\\n[[ "$FAIL_STAGE" != smoke ]]\\n')
    p.chmod(0o755)
"""
fake_powershell = """#!/bin/bash
[[ " $* " == *" -VerifyOnly "* ]] || exit 99
[[ "$FAIL_STAGE" != model ]] || exit 8
echo mock model hashes verified
"""
fake_cygpath = """#!/bin/bash
printf '%s\\n' "${@: -1}"
"""
def executable(p, content):
    p.write_text(content)
    p.chmod(0o755)

def case(name, available, fail, expected, stage, package=None):
    with tempfile.TemporaryDirectory(prefix="geo recovery ") as td:
        base=Path(td)
        # Rewrite ONLY the hard-coded native toolchain prefix in a disposable
        # script copy so the actual orchestration can execute using Linux mocks.
        # A space-free alias lets the test exercise the project path separately.
        tools=Path(tempfile.mkdtemp(prefix="geo_mock_tools_"))
        try:
            bin_dir=tools/"bin"; bin_dir.mkdir()
            for n,s in [("pkg-config.exe",fake_pkg),("g++.exe",fake_cxx),
                        ("powershell.exe",fake_powershell),("cygpath",fake_cygpath)]:
                executable(bin_dir/n,s)
            project=base/"project with spaces"
            for n in ["scripts","src","tests","dist"]: (project/n).mkdir(parents=True,exist_ok=True)
            (project/"src/face_engine.cpp").touch()
            (project/"dist/GeoFaceEngine.dll").write_bytes(b"old DLL")
            (project/"dist/face_runtime_path.txt").write_text("old marker")
            test_script=project/"scripts/build_face_engine.sh"
            test_script.write_text(script.replace("/ucrt64",str(tools)))
            env=dict(os.environ,MSYSTEM="UCRT64",FAKE_OPENCV=available,FAIL_STAGE=fail)
            result=subprocess.run(["bash",str(test_script)],env=env,cwd=base,
                                  text=True,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,timeout=30)
            log=(project/"logs/face_engine_build.log").read_text()
            assert (result.returncode==0)==expected, (name,result.returncode,result.stdout)
            assert stage in log,(name,log)
            if package: assert f"OpenCV package: {package} (" in log
            assert not list((project/"dist").glob(".face-build.*"))
            actual=(project/"dist/GeoFaceEngine.dll").read_bytes()
            marker=(project/"dist/face_runtime_path.txt").read_text()
            if expected:
                assert actual==b"validated candidate" and str(tools) in marker
            else:
                assert actual==b"old DLL" and marker=="old marker"
            print("PASS",name)
        finally:
            import shutil
            shutil.rmtree(tools)

case("OpenCV 5 preferred", "opencv5,opencv4", "", True, "[SUCCESS]", "opencv5")
case("OpenCV 4 fallback", "opencv4", "", True, "[SUCCESS]", "opencv4")
case("generic fallback", "opencv", "", True, "[SUCCESS]", "opencv")
case("missing OpenCV", "", "", False, "[opencv_detection]")
case("link failure retained", "opencv5", "compile", False, "Stage=compile_and_link")
case("model failure retained", "opencv5", "model", False, "Stage=model_integrity")
case("runtime failure retained", "opencv5", "smoke", False, "Stage=smoke_runtime")
