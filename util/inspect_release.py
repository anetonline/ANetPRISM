"""Verify staged archives contain the exact qualified binary bytes, never live data."""
import hashlib,io,json,pathlib,sys,tarfile,zipfile
root=pathlib.Path(__file__).resolve().parent.parent
release=pathlib.Path(sys.argv[1]).resolve();manifest={}
for line in (root/'util/release-binaries.sha256').read_text().splitlines():
 digest,name=line.split();assert hashlib.sha256((root/name).read_bytes()).hexdigest()==digest,name;manifest[name]=digest
for name in ('build-freebsd/anetprism','build-macos/anetprism'): # built and tested by the GitHub workflow
 if (root/name).exists():manifest[name]=hashlib.sha256((root/name).read_bytes()).hexdigest()
platforms={'linux-x64-static':'build-static/anetprism','linux-arm64-pi':'build-pi/anetprism','win64':'build-win/anetprism.exe','win32':'build-win32/anetprism.exe','freebsd-x64':'build-freebsd/anetprism','macos':'build-macos/anetprism'}
reports=[]
for archive in sorted(release.iterdir()):
 if not archive.name.endswith(('.zip','.tar.gz')):continue
 if archive.name.endswith('.zip'):
  with zipfile.ZipFile(archive) as z:
   assert z.testzip() is None;files={n:z.read(n) for n in z.namelist() if not n.endswith('/')}
 else:
  with tarfile.open(archive) as z:
   members=z.getmembers();assert all(not m.issym() and not m.islnk() for m in members)
   files={m.name:z.extractfile(m).read() for m in members if m.isfile()}
 assert all(not pathlib.PurePosixPath(n).is_absolute() and '..' not in pathlib.PurePosixPath(n).parts for n in files)
 report={'archive':archive.name,'sha256':hashlib.sha256(archive.read_bytes()).hexdigest(),'file_members':len(files),'installation_data_or_config':False}
 if '_source.' in archive.name:
  assert 'anetprism/third_party/OpenDoors/src/ODInEx1.c' in files
  assert 'anetprism/tests/legacy-v107/full/src/ibbs.c' in files
  assert not any(n.startswith(('anetprism/data/','anetprism/hub/','anetprism/build','anetprism/releases/')) for n in files)
 else:
  platform=next(p for p in platforms if '_'+p+'.' in archive.name);binary=platforms[platform];name=pathlib.Path(binary).name
  hits=[(n,data) for n,data in files.items() if pathlib.PurePosixPath(n).name==name];assert len(hits)==1
  digest=hashlib.sha256(hits[0][1]).hexdigest();assert digest==manifest[binary],(archive.name,digest,manifest[binary])
  for n in files:
   parts=pathlib.PurePosixPath(n).parts
   assert n=='FILE_ID.DIZ' or len(parts)==2 and parts[1] in (name,'README.md','LICENSE','THIRD-PARTY.txt','FILE_ID.DIZ','install-xtrn.ini') or len(parts)==3 and parts[1]=='docs' and (parts[2].endswith('.md') or parts[2]=='OPENDOORS-LICENSE.txt'),n
  report.update(qualified_binary=binary,binary_sha256=digest,exact_native_qualified_bytes=True)
 reports.append(report)
assert len(reports)==len(manifest)+1,len(reports)  # every listed program, plus the source
print(json.dumps(reports,indent=2))
