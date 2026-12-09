#!/usr/bin/env python3
"""Capture and verify the DHE03921D startup, without writing flash."""
import argparse, os, time
from pathlib import Path
import serial
parser=argparse.ArgumentParser()
parser.add_argument('--port',required=True)
parser.add_argument('--board',choices=['elecrow','tdisplay-s3'],default='elecrow')
parser.add_argument('--duration',type=int,default=23)
parser.add_argument('--reset',action='store_true')
parser.add_argument('--output',type=Path,default=Path('build/elecrow21/device-boot.log'))
args=parser.parse_args()
os.umask(0o077)
port=serial.Serial(port=None,baudrate=115200,timeout=.1)
port.dtr=False;port.rts=False;port.port=args.port;port.open()
try:
    port.reset_input_buffer()
    if args.reset:
        from esptool.reset import HardReset
        HardReset(port,uses_usb=True).reset()
    port.dtr=True
    started=time.monotonic();data=bytearray()
    while time.monotonic()-started<args.duration:
        data.extend(port.read(port.in_waiting or 1))
        if len(data)>65536:raise RuntimeError('Abnormally large serial output')
finally:
    port.dtr=False;port.close()
text=data.decode('utf-8',errors='replace')
args.output.parent.mkdir(parents=True,exist_ok=True);args.output.write_text(text)
for line in text.splitlines():
    if any(key in line for key in ('[thermostat]','[board]','[matter]','[http]','[memory]','[storage]','[network]','[health]','[render]','[i2c]','[sensor]','[wifi]','[wifi-test]','Guru Meditation','Backtrace','assert failed','panic')):print(line)
if any(key in text for key in ('Guru Meditation','Backtrace','assert failed','panic')):raise SystemExit('FAIL: device crashed')
if args.reset:
    for key in (('ST7701 480x480 initialized; touch=ready' if args.board=='elecrow' else 'ST7789 320x170 initialized; buttons=ready'),'[network] services=ready','[thermostat] LVGL ready;'):
        if key not in text:raise SystemExit('FAIL: startup marker missing: '+key)
if '[health]' not in text:raise SystemExit('FAIL: no health heartbeat received')
print('PASS: startup markers and health heartbeat, without crash')
