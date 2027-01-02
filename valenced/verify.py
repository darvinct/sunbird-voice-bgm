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
        assert b'Lid/darvinct/bgm/NativeAudio;' not in data
        assert b'Ldalvik/system/DexClassLoader;' in data
        assert b'Landroid/media/AudioRecord;' in data
        assert b'Lid/darvinct/bgm/MicPolicy;' in data
        assert b'Lid/darvinct/bgm/TestMicPolicy;' not in data
        assert b'getRoutedDevice' in data and b'getActiveRecordingConfiguration' in data
    with ZipFile(BytesIO(z.read('audio.jar'))) as jar:
        data = jar.read('classes.dex')
        assert data.startswith(b'dex\n')
        assert b'Lid/darvinct/bgm/NativeAudio;' in data
    assert sha256(z.read('libshadowhook.so')).hexdigest() == 'fc84287eac46e3bade2f7e07e3c9efdca005822e21191d6db5b8cb222d53e8a0'
    assert sha256(z.read('libshadowhook_nothing.so')).hexdigest() == 'f2cc6a6f94d7361be915daafff1d25b7b3af34972e7308ac540982cfd608bd32'
    for so in ['libbgm-val.so','libvcam-val.so','libshadowhook.so','libshadowhook_nothing.so','libvbgm.so']:
        data = z.read(so)
        assert data[:5] == b'\x7fELF\x02' and struct.unpack_from('<H',data,18)[0] == 183
    assert sha256(z.read('libbgm-val.so')).hexdigest() == 'ea95c0c23b5f4f25a09cf4fd5fabda26491c7127bed9f20eee7052244e5b698a'
    assert b'vcam_append' in z.read('libvcam-val.so')
    assert b'vcam_render' in z.read('libvcam-val.so')
    assert b'Lid/darvinct/bgm/CameraRoute;' in ZipFile(BytesIO(z.read('plugin.jar'))).read('classes.dex')
    assert b'libvcam-val.so' in ZipFile(BytesIO(z.read('plugin.jar'))).read('classes.dex')
    for method in ('boot','send','finishAudio','record','stage','cameraBoot','camera','appendVideo','renderFrame'):
        assert method.encode() in ZipFile(BytesIO(z.read('audio.jar'))).read('classes.dex')
        assert ('Java_id_darvinct_bgm_NativeAudio_'+method).encode() in z.read('libvbgm.so')
print('PASS ZIP, manifest, DEX, ARM64, mixer digest and JNI exports')
