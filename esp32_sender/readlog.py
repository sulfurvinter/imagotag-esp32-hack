# 2027-01-01 15:16 - Claude: print the sender's serial log. Usage: readlog.py [port] [reset]
import serial, time, sys
def op():
    while True:
        try: return serial.Serial(sys.argv[1] if len(sys.argv) > 1 and sys.argv[1] != 'reset' else '/dev/ttyACM0', 115200, timeout=0.2)
        except Exception: time.sleep(0.3)
s = op()
if 'reset' in sys.argv:
    s.dtr = False; s.rts = True; time.sleep(0.2); s.rts = False
end = time.time() + 30
while time.time() < end:
    try:
        d = s.read(4096)
        if d: print(d.decode(errors='replace'), end='', flush=True)
    except serial.SerialException:
        s.close(); s = op()
