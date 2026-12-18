if not __debug__:
    raise RuntimeError("Regression assertions must remain enabled")
"""Synthetic upgrade/rollback qualification using untouched v1.0.7 serializers."""
import hashlib,http.server,json,os,pathlib,shutil,subprocess,sys,tempfile,threading
new,old=map(lambda x:str(pathlib.Path(x).resolve()),sys.argv[1:3])
report_target=pathlib.Path(sys.argv[3]).resolve() if len(sys.argv)>3 else None
def durable_report(path,data):
    with path.open('w') as f:
        json.dump(data,f,indent=2);f.flush();os.fsync(f.fileno())
    if os.name!='nt':
        fd=os.open(str(path.parent),os.O_RDONLY|os.O_DIRECTORY)
        try:os.fsync(fd)
        finally:os.close(fd)
class Hub(http.server.BaseHTTPRequestHandler):
    calls=[];seen=set()
    def log_message(self,*a):pass
    def do_POST(self):
        o=json.loads(self.rfile.read(int(self.headers['Content-Length'])));self.calls.append(o['event_id']);self.seen.add(o['event_id']);self.send_response(200);self.end_headers();self.wfile.write(b'{"ok":1}')
    def do_GET(self):self.send_response(404);self.end_headers()
hub=http.server.ThreadingHTTPServer(('127.0.0.1',0),Hub);threading.Thread(target=hub.serve_forever,daemon=True).start()
def inventory(r):return {p.relative_to(r).as_posix():hashlib.sha256(p.read_bytes()).hexdigest() for p in r.rglob('*') if p.is_file()}
def fields(p):return dict(x.split('=',1) for x in p.read_text().splitlines())
try:
 with tempfile.TemporaryDirectory(prefix='apr-upgrade-') as td:
    r=pathlib.Path(td); installation=r/'installation';installation.mkdir()
    app=installation/('driver.exe' if sys.platform=='win32' else 'driver');shutil.copy2(old,app)
    def run(*args):
        out=subprocess.run([str(app),*args],cwd=installation,capture_output=True,text=True,timeout=120);assert out.returncode==0,(args,out.stdout,out.stderr);return out.stdout
    run('seed','549');run('save','FreshCharacter','0');players=sorted((installation/'data/players').glob('*.ply'));assert len(players)==550
    # All supported repository versions share this original serializer. Optional
    # preference keys were documented as defaultable; exercise that legacy shape.
    sparse=players[0]; sparse.write_text('\n'.join(x for x in sparse.read_text().splitlines() if not x.startswith(('pref_mouse=','pref_sound=','pref_music=','pref_ticker=')))+'\n')
    (installation/'hub').mkdir();cfg=installation/'hub/sync.json';cfg.write_text(json.dumps(dict(url=f'http://127.0.0.1:{hub.server_port}',bbs='Upgrade',secret='x'*32,chat_url='http://127.0.0.1:1/v1/chat')))
    names=installation/'data/names.dat';names.write_text('Synthetic Real\tUpgrade0001\n')
    chat=installation/'data/chat-history.tsv';chat.write_text('synthetic isolated historical chat\n')
    cache=installation/'data/interbbs-story.tsv';cache.write_text('Existing BBS\tExisting Player\t99999\n')
    acknowledged=b'anetprism\t20261216\tAcknowledged\t100\tstory\told1\n';pending=b'anetprism\t20261217\tPending\t200\tdaily\told2\n'
    outbox=installation/'data/interbbs-outbox.tsv';outbox.write_bytes(acknowledged+pending)
    cursor=installation/'data/interbbs-sync.cursor';cursor.write_text(str(len(acknowledged))+'\n')
    def eid(raw,off):return hashlib.sha256(b'Upgrade\0'+str(off).encode()+b'\0'+raw).hexdigest()
    Hub.seen.add(eid(acknowledged,0))
    oldfields={p.name:fields(p) for p in players};oldexports={fields(p)['name']:run('export',fields(p)['name']) for p in players}
    protected={p.relative_to(installation).as_posix():p.read_bytes() for p in [cfg,names,chat,outbox,cursor,cache]}
    # Discrepancies must be retained, not silently discarded.
    index=installation/'data/scores.tsv';index.write_text(index.read_text()+'Orphan\t9999999\t0\t0\t1\t0\t0\ncorrupt historical line\n')
    original_index=index.read_bytes();original_hash=hashlib.sha256(original_index).hexdigest()
    before=inventory(installation)
    assert before['data/scores.tsv']==original_hash
    baseline={'before_sha256':before,'player_fields':oldfields,'population':550,'before_checkpoint':len(acknowledged),'previous_index_sha256':original_hash,'previous_index_rows':original_index.decode().splitlines(),'outbox_records':[{'offset':0,'raw':acknowledged.decode(),'event_id':eid(acknowledged,0),'acknowledged':True},{'offset':len(acknowledged),'raw':pending.decode(),'event_id':eid(pending,len(acknowledged)),'acknowledged':False}]}
    if report_target:durable_report(report_target.with_suffix('.before.json'),baseline)
    shutil.copy2(new,app) # only the executable changes; data remains in place
    for name,expected in oldexports.items():assert run('export',name)==expected
    assert {p.name:fields(p) for p in players}==oldfields
    for path,data in protected.items():assert (installation/path).read_bytes()==data
    run('rank');assert (installation/f'data/scores-history/{original_hash}.tsv').read_bytes()==original_index
    population=index.read_text().splitlines();assert len(population)==550
    by_name={v['name']:v for v in oldfields.values()}
    assert all(int(x.split('\t')[1])==int(by_name[x.split('\t')[0]]['career']) for x in population)
    run('--sync');assert Hub.calls==[eid(pending,len(acknowledged))]
    assert outbox.read_bytes()==acknowledged+pending and int(cursor.read_text())==len(acknowledged+pending)
    run('--sync');assert len(Hub.calls)==1
    assert cfg.read_bytes()==protected['hub/sync.json'] and names.read_bytes()==protected['data/names.dat'] and chat.read_bytes()==protected['data/chat-history.tsv']
    # Rollback before gameplay: both implementations decode every player identically.
    shutil.copy2(old,app)
    for name,expected in oldexports.items():assert run('export',name)==expected
    # Post-gameplay simulation uses the real current serializer, preserving all
    # earned fields while updating just a synthetic character's career.
    shutil.copy2(new,app);target=next(p for p in players if fields(p)['name']=='Upgrade0001');old_mode=target.stat().st_mode
    run('advance','Upgrade0001');new_export=run('export','Upgrade0001')
    assert sys.platform=='win32' or target.stat().st_mode==old_mode
    shutil.copy2(old,app);assert run('export','Upgrade0001')==new_export
    report={'before_sha256':before,'after_sha256':inventory(installation),'player_fields':oldfields,'population':550,'pending_event_id':eid(pending,len(acknowledged)), 'before_checkpoint':len(acknowledged), 'after_checkpoint':len(acknowledged+pending), 'outbox_records':[{'offset':0,'raw':acknowledged.decode(),'event_id':eid(acknowledged,0),'acknowledged':True},{'offset':len(acknowledged),'raw':pending.decode(),'event_id':eid(pending,len(acknowledged)),'acknowledged':False}], 'lost_accounts':0,'lost_scores':0,'lost_progression':0,'resets':0,'lost_pending':0,'duplicates':0}
    report['previous_index_sha256']=original_hash;report['previous_index_rows']=baseline['previous_index_rows']
    if report_target:durable_report(report_target,report)
    print('upgrade/rollback: 550 original-serializer players; zero accounts, scores, progression or events lost; zero duplicate submissions: PASS')
finally:hub.shutdown();hub.server_close()
