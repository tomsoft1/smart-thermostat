"""Isolated loopback integration fixture. Does not use the live simulator's configuration."""
from pathlib import Path
import argparse, shutil, socket, subprocess, tempfile, time
parser=argparse.ArgumentParser()
parser.add_argument('--binary',default=str(Path(__file__).resolve().parents[1]/'build/lvgl/portal-tests'))
args=parser.parse_args()
broker=shutil.which('mosquitto') or '/opt/homebrew/sbin/mosquitto'
if not Path(broker).exists():
    raise SystemExit('Mosquitto is required for the MQTT integration fixture.')
with tempfile.TemporaryDirectory(prefix='thermostat-mqtt-') as directory:
    config=Path(directory)/'broker.conf'
    config.write_text('listener 18883 127.0.0.1\nallow_anonymous true\npersistence false\n')
    with (Path(directory)/'broker.log').open('w') as log:
        process=subprocess.Popen([broker,'-v','-c',str(config)],stdout=log,stderr=subprocess.STDOUT)
        try:
            for attempt in range(100):
                if process.poll() is not None:
                    raise RuntimeError('Test broker failed to start. Port 18883 may be occupied.')
                try:
                    with socket.create_connection(('127.0.0.1',18883),timeout=.1): break
                except OSError: time.sleep(.05)
            else: raise RuntimeError('Test broker did not become available')
            try:
                subprocess.run([args.binary,'18883'],check=True,timeout=40)
            except (subprocess.CalledProcessError,subprocess.TimeoutExpired):
                log.flush()
                print((Path(directory)/'broker.log').read_text())
                raise
        finally:
            process.terminate()
            try: process.wait(timeout=3)
            except subprocess.TimeoutExpired:
                process.kill();process.wait()
