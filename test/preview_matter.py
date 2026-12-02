#!/usr/bin/env python3
"""Local UI fixture only. No radio, real credentials or external broker involved."""
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
import json, subprocess, time
root=Path(__file__).resolve().parents[1]
svg=subprocess.check_output([str(root/'build/native/matter-tests'),'--qr','MT:Y.K9042C00KA0648G00'],text=True)
window=0
operations={}
config={'wifi':{'ssid':'Maison (simulation)','hostname':'thermostat','open':False},'shelly':{'host':'','port':80,'relay_id':0,'inverted':True,'simulate':True,'enabled':False},'mqtt':{'host':'','port':8883,'username':'','tls':True,'enabled':False,'ca':'','device_id':'thermostat-demo','topic_prefix':''},'weather':{'enabled':False,'city':''}}
class Handler(BaseHTTPRequestHandler):
 def log_message(self,*args):pass
 def respond(self,value,status=200,kind='application/json'):
  data=json.dumps(value).encode() if kind=='application/json' else value
  self.send_response(status);self.send_header('Content-Type',kind);self.send_header('Cache-Control','no-store');self.send_header('Content-Length',str(len(data)));self.end_headers();self.wfile.write(data)
 def do_GET(self):
  if self.path in ['/', '/app.js','/style.css']:
   filename={'/':'index.html','/app.js':'app.js','/style.css':'style.css'}[self.path]
   return self.respond((root/'data/web'/filename).read_bytes(),kind={'index.html':'text/html','app.js':'application/javascript','style.css':'text/css'}[filename])
  if self.path=='/api/public':return self.respond({'simulated':True})
  if self.headers.get('Authorization')!='Bearer local-fixture':return self.respond({'error':'Authentification requise'},401)
  if self.path=='/api/config':return self.respond(config)
  if self.path=='/api/wifi/networks':return self.respond({'state':'idle','networks':[]})
  if self.path=='/api/weather/locations':return self.respond({'state':'idle','locations':[]})
  if self.path=='/api/status':return self.respond({'simulated':True,'configuration_saved':True,'remaining_seconds':600,'temperature':18.5,'humidity':52,'setpoint':21.5,'heating_requested':True,'heating_enabled':True,'wifi':{'state':'connected','ssid':'Maison (simulation)','hostname':'thermostat','ip':'127.0.0.1'},'shelly':{'state':'idle'},'mqtt':{'state':'idle'},'weather':{'state':'disabled'},'matter':{'supported':True,'started':True,'commissioned':False,'window_open':time.time()<window,'detail':'Simulation locale : aucune association réelle','free_internal':85000,'largest_internal':60000}})
  if self.path=='/api/matter/pairing':return self.respond({'manual_code':'34970112332','qr_payload':'MT:Y.K9042C00KA0648G00','qr_svg':svg}) if time.time()<window else self.respond({'error':'Fenêtre fermée'},409)
  if self.path.startswith('/api/operations/'):return self.respond(operations.get(int(self.path.rsplit('/',1)[1]),{}))
  if self.path=='/api/logs':return self.respond({'logs':[]})
  return self.respond({})
 def do_POST(self):
  global window
  body=json.loads(self.rfile.read(int(self.headers.get('Content-Length',0))) or '{}')
  if self.path=='/api/login':return self.respond({'token':'local-fixture'}) if body.get('code')=='0000' else self.respond({'error':'Code incorrect'},401)
  if self.headers.get('Authorization')!='Bearer local-fixture':return self.respond({'error':'Authentification requise'},401)
  if self.path in ['/api/matter/open','/api/matter/close']:
   opened=self.path.endswith('open');window=time.time()+300 if opened else 0
   ident=len(operations)+1;operations[ident]={'state':'success','kind':'matter_open' if opened else 'matter_close','detail':'Appairage ouvert (simulation)' if opened else 'Appairage fermé (simulation)'}
   return self.respond({'operation_id':ident},202)
  return self.respond({})
print('Matter UI fixture: http://127.0.0.1:18879 — access code 0000',flush=True)
ThreadingHTTPServer(('127.0.0.1',18879),Handler).serve_forever()
