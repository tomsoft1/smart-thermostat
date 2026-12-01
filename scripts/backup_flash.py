#!/usr/bin/env python3
"""Read-only, resumable ESP flash backup. Blank blocks are reconstructed only after device MD5 verification."""
import argparse, hashlib, json, os
from pathlib import Path
import esptool
parser=argparse.ArgumentParser()
parser.add_argument('--port',required=True)
parser.add_argument('--output',type=Path,required=True)
parser.add_argument('--size',type=lambda x:int(x,0),default=0x1000000)
args=parser.parse_args()
os.umask(0o077)
args.output.parent.mkdir(parents=True,exist_ok=True)
metadata_path=args.output.with_suffix('.json')
block_size=0x10000
esp=esptool.detect_chip(port=args.port,baud=921600)
try:
    esp=esp.run_stub()
    esptool.cmds.attach_flash(esp)
    esp.flash_set_parameters(args.size)
    mac=':'.join(f'{b:02x}' for b in esp.read_mac())
    metadata={'mac':mac,'size':args.size,'block_size':block_size,'completed':{}}
    if metadata_path.exists() and args.output.exists() and args.output.stat().st_size==args.size:
        previous=json.loads(metadata_path.read_text())
        if previous.get('mac')==mac and previous.get('size')==args.size and previous.get('block_size')==block_size:metadata=previous
    if not metadata['completed']:
        with args.output.open('wb') as out:
            for offset in range(0,args.size,block_size):out.write(b'\xff'*min(block_size,args.size-offset))
    os.chmod(args.output,0o600)
    with args.output.open('r+b') as out:
        for offset in range(0,args.size,block_size):
            size=min(block_size,args.size-offset)
            digest=esp.flash_md5sum(offset,size).lower()
            out.seek(offset);local=out.read(size)
            if hashlib.md5(local).hexdigest()==digest:kind='verified/blank'
            else:
                data=esp.read_flash(offset,size)
                if len(data)!=size or hashlib.md5(data).hexdigest()!=digest:raise RuntimeError('Read verification failed')
                out.seek(offset);out.write(data);out.flush();os.fsync(out.fileno());kind='read'
            metadata['completed'][str(offset)]=digest
            temporary=metadata_path.with_suffix('.json.tmp');temporary.write_text(json.dumps(metadata));os.replace(temporary,metadata_path)
            print(f'Backup {offset+size}/{args.size} ({(offset+size)*100//args.size}%) {kind}',flush=True)
    data=args.output.read_bytes()
    if hashlib.md5(data).hexdigest()!=esp.flash_md5sum(0,args.size).lower():raise RuntimeError('Whole-flash MD5 mismatch')
    metadata['sha256']=hashlib.sha256(data).hexdigest();metadata['verified']=True
    metadata_path.write_text(json.dumps(metadata,indent=2));print('BACKUP VERIFIED '+metadata['sha256'],flush=True)
finally:
    esp.hard_reset()
    esp._port.close()
