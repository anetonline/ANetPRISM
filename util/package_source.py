"""Build a self-contained source ZIP from an explicit non-data allowlist."""
import pathlib,sys,zipfile
root=pathlib.Path(__file__).resolve().parent.parent
names=['CMakeLists.txt','README.md','install-xtrn.ini','LICENSE','THIRD-PARTY.txt','FILE_ID.DIZ','.gitignore','.gitattributes','src','tests','docs','tools','util','cmake','patches','third_party','.github']
with zipfile.ZipFile(sys.argv[1],'w',zipfile.ZIP_DEFLATED) as archive:
 for name in names:
  path=root/name
  if not path.exists():continue
  for file in sorted(path.rglob('*')) if path.is_dir() else [path]:
   if file.is_file() and not any(x in ('__pycache__','.git','.aws','.codex','.agents') or x.startswith('build') for x in file.relative_to(root).parts[:-1]):
    if file.is_symlink():raise RuntimeError(f'Unexpected source symlink: {file}')
    archive.write(file,'anetprism/'+str(file.relative_to(root)))
