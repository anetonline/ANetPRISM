if not __debug__:
    raise RuntimeError("Regression assertions must remain enabled")
"""Portable equivalent of CTest for native hosts without CMake installed."""
import pathlib,subprocess,sys
root=pathlib.Path(__file__).resolve().parent;build=pathlib.Path(sys.argv[1]).resolve();suffix='.exe' if sys.platform=='win32' else ''
def exe(n):return str(build/(n+suffix))
tests=[[sys.executable,str(root/'drop_test.py'),exe('test_drop')],[exe('test_board')],[exe('test_daily')],[exe('test_input')],[exe('test_pad')],[exe('test_inherited')],
 [exe('test_finale')],[sys.executable,str(root/'history.py'),exe('test_driver')],[sys.executable,str(root/'permissions.py'),exe('test_driver')],
 [sys.executable,str(root/'regression.py'),exe('test_driver')],
 [sys.executable,str(root/'test_hub.py'),exe('test_driver')],
 [sys.executable,str(root/'upgrade.py'),exe('test_driver'),exe('legacy_driver'),str(build/'upgrade-report.json')],
 [sys.executable,str(root/'locking.py'),exe('test_driver')],
 [sys.executable,str(root/'compatibility.py'),exe('test_driver'),exe('legacy_driver')]]
for t in tests:subprocess.run(t,cwd=build,check=True,timeout=600)
print(f'{len(tests)}/{len(tests)} native regression suites PASS')
