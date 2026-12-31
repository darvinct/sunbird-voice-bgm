from hashlib import sha256
from io import BytesIO
from pathlib import Path
from zipfile import ZipFile
import json,struct
root = Path(__file__).resolve().parent
digest, filename = (root/'SHA256SUMS').read_text().split()
assert sha256((root/filename).read_bytes()).hexdigest() == digest
with ZipFile(root/filename) as z:
    assert not z.testzip()
    manifest = json.loads(z.read('manifest.json'))
    assert manifest == json.loads((root/'manifest.json').read_text())
    assert manifest['format'] == 1 and set(manifest['dependencies']) == {'discord','valenced.api'}
    android = manifest['dist']['android']
    with ZipFile(BytesIO(z.read(android['path']))) as jar:
        data = jar.read('classes.dex')
        assert data.startswith(b'dex\n')
        assert ('L'+android['class'].replace('.','/')+';').encode() in data
        assert b'Lapp/valenced/plugins/PluginBuilder;' in data
    for so in ['libbgm-v06.so','libshadowhook.so','libvbgm.so']:
        data = z.read(so)
        assert data[:5] == b'\x7fELF\x02' and struct.unpack_from('<H',data,18)[0] == 183
    assert sha256(z.read('libbgm-v06.so')).hexdigest() == '840d3aa7b3809cba5f546745d12418be7ddae5888b33372aee64f7b5db18ad26'
    for method in ('boot','send','finishAudio'):
        assert ('Java_id_darvinct_bgm_Player_'+method).encode() in z.read('libvbgm.so')
print('PASS ZIP, manifest, DEX, ARM64, mixer digest and JNI exports')
