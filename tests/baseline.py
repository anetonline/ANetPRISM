if not __debug__:
    raise RuntimeError("Regression assertions must remain enabled")
"""Reproduce the four independently reported defects against an old driver."""
import concurrent.futures, http.server, json, pathlib, subprocess, sys, tempfile, threading, time
exe = str(pathlib.Path(sys.argv[1]).resolve())
with tempfile.TemporaryDirectory(prefix='apr-baseline-') as td:
    root=pathlib.Path(td); (root/'data/players').mkdir(parents=True)
    def run(*args): return subprocess.run([exe,*args],cwd=root,capture_output=True,text=True)
    (root/'data/scores.lock').mkdir()
    with concurrent.futures.ThreadPoolExecutor(max_workers=64) as pool:
        list(pool.map(lambda i: run('save',f'P{i:04}',str(i+1)),range(1000)))
    lines=(root/'data/scores.tsv').read_text().splitlines()
    print('contention: player files=',len(list((root/'data/players').glob('*.ply'))),'index rows=',len(lines),'lost=',1000-len(lines), flush=True)
    (root/'data/scores.lock').rmdir()
    (root/'data/scores.tsv').unlink()
    for i in range(20): run('save',f'Rank{i:02}',str(i+1))
    ranks=run('rank').stdout.splitlines()
    print('ranking expected Rank19 20; got',ranks[0],flush=True)
    target=next((root/'data/players').glob('rank00-*.ply')); target.write_text('name=Rank00\ncareer=broken')
    print('malformed load expected -1; got',run('load','Rank00').stdout.strip(),flush=True)
    class Hub(http.server.BaseHTTPRequestHandler):
        calls=[]
        def log_message(self,*a): pass
        def do_POST(self):
            obj=json.loads(self.rfile.read(int(self.headers['Content-Length']))); self.calls.append(obj)
            self.send_response(400 if obj['player']=='Bad' else 200); self.end_headers(); self.wfile.write(b'{"error":"invalid_score"}' if obj['player']=='Bad' else b'{"ok":1}')
        def do_GET(self): self.send_response(404); self.end_headers()
    server=http.server.ThreadingHTTPServer(('127.0.0.1',0),Hub); threading.Thread(target=server.serve_forever,daemon=True).start()
    (root/'hub').mkdir(); (root/'hub/sync.json').write_text(json.dumps(dict(url=f'http://127.0.0.1:{server.server_port}',bbs='Test',secret='x'*32)))
    (root/'data/interbbs-outbox.tsv').write_text('anetprism\t20261217\tBad\t1\tstory\tt1\nanetprism\t20261217\tGood\t2\tstory\tt2\n')
    run('--sync'); run('--sync')
    print('queue requests after two syncs:',[x['player'] for x in Hub.calls],flush=True)
    server.shutdown()
