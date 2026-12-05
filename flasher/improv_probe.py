import serial, time, sys

print('opening...', flush=True)
s = serial.Serial('COM9', 115200, timeout=0.2)
print('opened', flush=True)
time.sleep(0.5)
s.read(s.in_waiting or 1)   # drain whatever is pending
pkt = bytearray(b'IMPROV' + bytes([1, 3, 2, 2, 0]))
pkt.append(sum(pkt) & 0xFF)
s.write(pkt)
print('sent', flush=True)
time.sleep(2.0)
data = s.read(s.in_waiting or 1)
print(len(data), 'bytes:', data.hex(' '), flush=True)
print(repr(data[:300]), flush=True)
s.close()
print('done', flush=True)
