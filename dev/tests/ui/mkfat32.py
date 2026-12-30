"""An empty FAT32 image, as the storage of the reader is formatted (mkfs.vfat is not in this WSL).
python3 -I mkfat32.py <file> <megabytes, 40 or more>"""
import struct, sys
path, mb = sys.argv[1], int(sys.argv[2])
SECTOR, CLUSTER, RESERVED, FATS = 512, 1, 32, 2
total = mb * 2048
size = 1
while (total - RESERVED - FATS * size) // CLUSTER + 2 > size * SECTOR // 4:
    size += 1
assert (total - RESERVED - FATS * size) // CLUSTER >= 65525, 'too small for FAT32'
boot = bytearray(SECTOR)
boot[0:11] = b'\xEB\x58\x90MSWIN4.1'
struct.pack_into('<HBHBHHBHHHII', boot, 11, SECTOR, CLUSTER, RESERVED, FATS, 0, 0, 0xF8, 0, 63, 255, 0, total)
struct.pack_into('<IHHIHH', boot, 36, size, 0, 0, 2, 1, 6)
boot[64], boot[66] = 0x80, 0x29
struct.pack_into('<I', boot, 67, 0x12345678)
boot[71:90] = b'READER     FAT32   '
boot[510:512] = b'\x55\xAA'
info = bytearray(SECTOR)
info[0:4], info[484:488], info[508:512] = b'RRaA', b'rrAa', b'\x00\x00\x55\xAA'
struct.pack_into('<II', info, 488, 0xFFFFFFFF, 0xFFFFFFFF)
with open(path, 'wb') as f:
    f.truncate(total * SECTOR)
    for at, data in ((0, boot), (1, info), (6, boot), (7, info)):
        f.seek(at * SECTOR); f.write(data)
    for i in range(FATS):
        f.seek((RESERVED + i * size) * SECTOR); f.write(struct.pack('<III', 0x0FFFFFF8, 0x0FFFFFFF, 0x0FFFFFFF))
