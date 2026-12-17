import os
import sys

src_dir, prefix, out = sys.argv[1], sys.argv[2].strip('/'), sys.argv[3]
entries = []
for root, dirs, files in os.walk(src_dir):
    rel = os.path.relpath(root, src_dir).replace('\\', '/')
    base = prefix if rel == '.' else prefix + '/' + rel
    for d in sorted(dirs):
        entries.append((base + '/' + d, None))
    for f in sorted(files):
        entries.append((base + '/' + f, os.path.join(root, f)))


def hdr(name, mode, size, ino, nlink=1):
    namebytes = name.encode() + b'\x00'
    fields = [ino, mode, 0, 0, nlink, 0, size, 0, 0, 0, 0, len(namebytes), 0]
    h = b'070701' + b''.join(b'%08X' % v for v in fields)
    body = h + namebytes
    body += b'\x00' * (-len(body) % 4)
    return body


with open(out, 'wb') as o:
    ino = 100
    for name, path in entries:
        if path is None:
            o.write(hdr(name, 0o040755, 0, ino, nlink=2))
        else:
            data = open(path, 'rb').read()
            o.write(hdr(name, 0o100644, len(data), ino))
            o.write(data)
            o.write(b'\x00' * (-len(data) % 4))
        ino += 1
    o.write(hdr('TRAILER!!!', 0, 0, ino))
print('wrote', out, len(entries), 'entries')
