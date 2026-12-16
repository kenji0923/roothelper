#!/usr/bin/env python3
"""Check crop/rotation, 300 dpi output and replacement of a DataSaver-sized PNG."""
from pathlib import Path
import struct
import subprocess
import sys
import tempfile


def write_pdf(path,pages,rotation):
    objects=[b'<< /Type /Catalog /Pages 2 0 R >>',b'']
    ids=[]
    for _ in range(pages):
        page=len(objects)+1;ids.append(page)
        objects.append(f'<< /Type /Page /Parent 2 0 R /MediaBox [0 0 144 72] /CropBox [0 0 144 72] /Rotate {rotation} /Resources << >> /Contents {page+1} 0 R >>'.encode())
        stream=b'0 0 0 RG 1 w 10 10 m 130 60 l S\n'
        objects.append(b'<< /Length '+str(len(stream)).encode()+b' >>\nstream\n'+stream+b'endstream')
    objects[1]=b'<< /Type /Pages /Kids ['+b' '.join(f'{i} 0 R'.encode() for i in ids)+f'] /Count {pages} >>'.encode()
    data=bytearray(b'%PDF-1.4\n');offsets=[0]
    for i,obj in enumerate(objects,1):offsets.append(len(data));data+=f'{i} 0 obj\n'.encode()+obj+b'\nendobj\n'
    xref=len(data);data+=f'xref\n0 {len(objects)+1}\n0000000000 65535 f \n'.encode()
    for offset in offsets[1:]:data+=f'{offset:010} 00000 n \n'.encode()
    data+=f'trailer\n<< /Size {len(objects)+1} /Root 1 0 R >>\nstartxref\n{xref}\n%%EOF\n'.encode();path.write_bytes(data)


def dimensions(path):
    data=path.read_bytes()
    assert data[:8]==b'\x89PNG\r\n\x1a\n'
    marker=data.index(b'pHYs')+4
    x,y,unit=struct.unpack('>IIB',data[marker:marker+9])
    assert (x,y,unit)==(11811,11811,1)
    return struct.unpack('>II',data[16:24])


script=Path(sys.argv[1]).resolve()
with tempfile.TemporaryDirectory(prefix='process-pdf-test-') as tmp:
    root=Path(tmp);(root/'png').mkdir()
    (root/'png/single.png').write_bytes(b'old DataSaver output')
    write_pdf(root/'single.pdf',1,90)
    subprocess.run([str(script),str(root/'single.pdf')],check=True)
    assert dimensions(root/'png/single.png')==(300,600)
    info=subprocess.check_output(['pdfinfo',str(root/'single.pdf')],text=True)
    assert 'Page rot:        0' in info
    write_pdf(root/'multi.pdf',2,0)
    subprocess.run([str(script),str(root/'multi.pdf')],check=True)
    assert dimensions(root/'png/multi-1.png')==(600,300)
    assert dimensions(root/'png/multi-2.png')==(600,300)
    # Repeat must also replace a same-name image, not leave a stale preview.
    (root/'png/single.png').write_bytes(b'stale')
    subprocess.run([str(script),str(root/'single.pdf')],check=True)
    assert dimensions(root/'png/single.png')==(300,600)
print('ProcessPDF: rotation, single/multi-page 300 dpi and overwrite passed')
