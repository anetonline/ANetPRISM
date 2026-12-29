"""A line dropped in the middle of a Daily, a Gauntlet or a Story fight keeps what was earned.
    tests/hangup.py anetprism socket|pty|ptyneg|pty0 TIMES daily|gauntlet|story
The program must be built with -DAPR_TESTING=ON ('!' plays a legal move)."""
import os,sys,pty,socket,select,shutil,subprocess,tempfile,time,re,struct,fcntl,termios,glob,random
exe,how,n=sys.argv[1],sys.argv[2],int(sys.argv[3]); what=sys.argv[4] if len(sys.argv)>4 else 'daily'
tally={}
for i in range(n):
    d=tempfile.mkdtemp(prefix='hang-'); shutil.copy2(exe,d+'/anetprism'); os.mkdir(d+'/data'); open(d+'/data/names.dat','w').write('Tester\tTester\n')
    m,s=pty.openpty(); fcntl.ioctl(s,termios.TIOCSWINSZ,struct.pack('HHHH',24,80,0,0))
    rest='\n38400\nTEST\n1\nTester\nTester\n100\n60\n1\n1\n'
    if how=='socket':
        a,b=None,None
        l=socket.create_server(('127.0.0.1',0)); a=socket.create_connection(l.getsockname()); b,_=l.accept(); l.close()
        open(d+'/door32.sys','w').write('2\n%d'%b.fileno()+rest)
        p=subprocess.Popen([d+'/anetprism','-D','door32.sys'],cwd=d,stdin=subprocess.DEVNULL,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL,pass_fds=(b.fileno(),)); b.close(); fd=a.fileno(); os.close(m)
    else:
        open(d+'/door32.sys','w').write({'pty':'stdio\n0','ptyneg':'2\n-1','pty0':'0\n0'}[how]+rest)
        def pre():
            os.setsid(); fcntl.ioctl(0,termios.TIOCSCTTY,0)
        p=subprocess.Popen([d+'/anetprism','-D','door32.sys'],cwd=d,stdin=s,stdout=s,stderr=s,preexec_fn=pre); fd=m
    os.close(s); out=b''
    def drain(t):
        global out
        end=time.time()+t
        while time.time()<end:
            if select.select([fd],[],[],.03)[0]:
                try: out+=os.read(fd,65536)
                except OSError: return
    def expect(t,sec=20):
        global out
        end=time.time()+sec
        while t not in out:
            drain(.1)
            if time.time()>end or p.poll() is not None: sys.exit('no %r: %r exit %s'%(t,out[-300:],p.poll()))
        out=b''
    expect(b'Daily:'); os.write(fd,{'daily':b'd','gauntlet':b'g','story':b's'}[what]); expect({'daily':b'Daily Prism','gauntlet':b'wave after wave','story':b'Gray World'}[what]); os.write(fd,b'\r'); drain(1); (os.write(fd,b'\r'),drain(1.5)) if what=='story' else 0
    for _ in range(int(os.environ.get("MOVES","9"))): os.write(fd,b'!'); drain(2.2)
    drain(random.random()*.4)
    if how=='socket': a.close()
    else: os.close(fd)
    try: rc=p.wait(15)
    except subprocess.TimeoutExpired: p.kill(); p.wait(); rc='STUCK'
    t=dict(x.split('=',1) for x in open(glob.glob(d+'/data/players/*.ply')[0]).read().splitlines() if '=' in x)
    sc=int(t[{'daily':'daily_score','gauntlet':'gauntlet_best','story':'career'}[what]])
    if i==0: print({k:t[k] for k in ('daily_score','daily_done','gauntlet_best','gauntlet_wave','career','shards','battles','wins','losses')}); q=glob.glob(d+'/data/*outbox*')
    k=(rc,'kept' if sc else 'LOST'); tally[k]=tally.get(k,0)+1; shutil.rmtree(d)
print(how,what,tally)
if any(k[1]=='LOST' or k[0] not in (0,1) for k in tally): sys.exit('FAILED')
