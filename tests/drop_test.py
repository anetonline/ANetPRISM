if not __debug__:
    raise RuntimeError("Regression assertions must remain enabled")
import pathlib,subprocess,sys,tempfile
exe=str(pathlib.Path(sys.argv[1]).resolve())
with tempfile.TemporaryDirectory(prefix='apr-drop-') as td:
 subprocess.run([exe],cwd=td,check=True)
