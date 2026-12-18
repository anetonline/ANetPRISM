"""Full applications; baseline source bytes are archived from commit 489bbc0."""
import hashlib,json,pathlib,shutil,subprocess,sys
root=pathlib.Path(__file__).resolve().parent.parent
work=pathlib.Path(sys.argv[1]).resolve();work.mkdir(parents=True,exist_ok=True)
manifest=json.loads((root/'tests/legacy-v107/full-source-sha256.json').read_text())
for name,digest in manifest['files'].items():
 assert hashlib.sha256((root/'tests/legacy-v107/full'/name).read_bytes()).hexdigest()==digest,name
stage=work/'baseline-source'
if not stage.exists():
 shutil.copytree(root/'tests/legacy-v107/full',stage)
 shutil.copytree(root/'third_party/OpenDoors',stage/'third_party/OpenDoors')
for source,build in [(stage,work/'v107'),(root,work/'v108')]:
 subprocess.run(['cmake','-S',str(source),'-B',str(build),'-DBUILD_TESTING=OFF','-DAPR_TESTING=OFF','-DOPENDOORS_BUILD_SHARED=OFF'],check=True,stdout=subprocess.DEVNULL)
 subprocess.run(['cmake','--build',str(build),'-j4'],check=True,stdout=subprocess.DEVNULL)

# Fixture generation uses the original serializer, not a reimplementation.
command=['cc','-O2','-DAPR_LEGACY_DRIVER','-I',str(stage/'src'),'-I',str(root/'src'),str(root/'tests/support/driver.c'),str(stage/'src/player.c'),str(stage/'src/ibbs.c'),'-o',str(work/'legacy-fixtures')]
if sys.platform=='win32':command.append('-lwinhttp')
subprocess.run(command,check=True)
