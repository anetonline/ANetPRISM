"""Optional Linux full-release OpenDoors integration. Synthetic installation only."""
import datetime,hashlib,json,os,pathlib,pty,select,shutil,socket,struct,subprocess,sys,termios,time,fcntl
if not __debug__:raise RuntimeError('Assertions required')
root=pathlib.Path(__file__).resolve().parent.parent
base=pathlib.Path(sys.argv[1]).resolve();base.mkdir(parents=True,exist_ok=True)
exe=pathlib.Path(sys.argv[2]).resolve();results=[]
def session(label,disconnect=False,delay=0):
 d=base/label;d.mkdir();shutil.copy2(exe,d/'anetprism');(d/'data').mkdir();name='Disconnect Tester' if disconnect else 'Integration Tester';(d/'data/names.dat').write_text(name+'\t'+name+'\n')
 listener=socket.socket();listener.bind(('127.0.0.1',0));listener.listen();client=socket.create_connection(listener.getsockname());server,_=listener.accept();listener.close()
 drop=d/'door32.sys';text=f'2\n{server.fileno()}\n38400\nISOLATED BBS RC TEST\n1\n{name}\n{name}\n100\n60\n1\n1\n';drop.write_text(text)
 m,s=pty.openpty();fcntl.ioctl(s,termios.TIOCSWINSZ,struct.pack('HHHH',24,80,0,0));before=termios.tcgetattr(s)
 p=subprocess.Popen([str(d/'anetprism'),'-D',str(drop)],cwd=d,stdin=s,stdout=s,stderr=s,pass_fds=(server.fileno(),),start_new_session=True);server.close();out=bytearray();local=bytearray();start=0
 def drain(seconds):
  end=time.monotonic()+seconds
  while time.monotonic()<end:
   for fd in select.select([m,client],[],[],.05)[0]:
    try:data=client.recv(65536) if fd is client else os.read(m,65536)
    except (OSError,ConnectionError):continue
    if data:(out if fd is client else local).extend(data)
 def send(key,seconds=.35):client.sendall(key);drain(seconds)
 def expect(text,seconds=20):
  nonlocal start
  end=time.monotonic()+seconds
  while text not in out[start:] and p.poll() is None and time.monotonic()<end:drain(.1)
  assert text in out[start:],(label,text,p.poll(),bytes(out[-500:]));start=len(out)
 try:
  expect(b'Daily:')
  if disconnect:
   if delay:drain(delay)
   kept=next((d/'data/players').glob('*.ply')).read_text()
   client.shutdown(socket.SHUT_RDWR);client.close()
   # Wait without the closed descriptor in select.
   p.wait(timeout=20)
  else:
   send(b'h');expect(b'Hall of Fame');send(b'\x1b[C');send(b'q');expect(b'Daily:')
   send(b's');expect(b'The Gray World');send(b'\r');expect(b'The World Map');send(b'c');expect(b'Camp');send(b'q');send(b'q');expect(b'Daily:')
   send(b'd');expect(b'The Daily Prism');send(b'\r');expect(b'MOVES LEFT')
   day=int(datetime.datetime.now(datetime.timezone.utc).strftime('%Y%m%d'))
   raw=subprocess.check_output([str(root/'build-test/mixed-clients/v108-daily')],input=f'{day}\n'.encode());g=[list(raw[4+i*4:8+i*4]) for i in range(64)]
   def legal(a,b):
    if g[a][2] or g[b][2] or g[a][0]==6 or g[b][0]==6:return False
    if g[a][0]==7 or g[b][0]==7:return True
    g[a],g[b]=g[b],g[a]
    yes=any(g[y*8+x][0]<6 and ((x<6 and g[y*8+x][0]==g[y*8+x+1][0]==g[y*8+x+2][0]) or (y<6 and g[y*8+x][0]==g[(y+1)*8+x][0]==g[(y+2)*8+x][0])) for y in range(8) for x in range(8))
    g[a],g[b]=g[b],g[a];return yes
   a,b=next((a,b) for a in range(64) for b in (a+1,a+8) if b<64 and (b==a+8 or a//8==b//8) and legal(a,b))
   # Real terminal SGR mouse click/click/release sequence; no gameplay shortcuts.
   for cell in (a,b):
    x=4+(cell%8)*6;y=4+(cell//8)*2
    send(f'\x1b[<0;{x};{y}M'.encode(),.12);send(f'\x1b[<0;{x};{y}m'.encode(),1.0)
   send(b'q');expect(b'End today');send(b'y');expect(b'Daily Prism ended');send(b'\r');expect(b'Daily:')
   saved=next((d/'data/players').glob('*.ply')).read_text();fields=dict(line.split('=',1) for line in saved.splitlines() if '=' in line)
   assert int(fields['daily_score'])>0 and fields['daily_done']=='1',fields
   send(b'g');expect(b'The Gauntlet');send(b'\r',1);send(b'h');send(b'\x1b[C');send(b'q');expect(b'End this Gauntlet');send(b'y');expect(b'The Gauntlet ends');send(b'\r');expect(b'Daily:');client.sendall(b'q')
   # Listen until the door closes the line: a busy machine can take a while.
   end=time.monotonic()+30
   while time.monotonic()<end and not (select.select([client],[],[],0)[0] and client.recv(1,socket.MSG_PEEK)==b''):drain(.05)
   p.wait(timeout=10)
   assert b'\x1b[?7h\x1b[?25h' in out
   assert termios.tcgetattr(s)==before,'TTY not restored'
  # After a hang-up, 1 means OpenDoors saw it first and 0 that the door did.
  # Both save and unlock; anything else (a signal is negative) is a failure.
  assert p.returncode in ((0,1) if disconnect else (0,)),p.returncode
  if disconnect:
   fields=lambda t:{k:v for k,v in (x.split('=',1) for x in t.splitlines() if '=' in x) if k!='last_seen'}
   now=next((d/'data/players').glob('*.ply')).read_text();assert fields(now)==fields(kept) and len(fields(now))>10,(kept,now)
  assert termios.tcgetattr(s)==before,'TTY not restored'
  for guard in (d/'data/players').glob('*.guard'):
   with guard.open('rb') as lock:fcntl.flock(lock,fcntl.LOCK_EX|fcntl.LOCK_NB)
  assert len(list((d/'data/players').glob('*.ply')))==1
  assert drop.read_text()==text
  results.append({'session':label,'exit':p.returncode,'remote_bytes':len(out),'passed':True,'checks':'inherited TCP DOOR32, remote disconnect, saved account' if disconnect else 'OpenDoors TCP DOOR32, Hall of Fame, Story/map/camp, Daily legal mouse swap and scored save, Gauntlet enter/hint/keyboard/flee/save, clean exit, ANSI and PTY restoration','daily_score':None if disconnect else int(fields['daily_score'])})
 finally:
  if p.poll() is None:p.terminate();p.wait(timeout=5)
  (d/'remote.ansi').write_bytes(out);(d/'sysop.ansi').write_bytes(local)
  client.close();os.close(m);os.close(s)
session('tcp-session');[session(f'tcp-disconnect-{i}',True,i*.07) for i in range(12)]
(base/'results.json').write_text(json.dumps(results,indent=2)+'\n');print(json.dumps(results,indent=2))
