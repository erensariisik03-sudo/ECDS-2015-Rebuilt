"""Build/sign a real native ARM64 + ARMv7a APK, without Unity, Gradle or Java sources."""
from pathlib import Path
import argparse, base64, hashlib, json, os, re, shutil, struct, subprocess, tempfile, zipfile

ROOT=Path(__file__).resolve().parents[1]
DEFAULT_ABIS=('arm64-v8a','armeabi-v7a')

def run(*args):subprocess.run([str(x) for x in args],check=True)

def elf_info(path,abi):
    b=path.read_bytes()
    if abi=='arm64-v8a':
        if b[:6]!=b'\x7fELF\x02\x01' or struct.unpack_from('<H',b,18)[0]!=183:
            raise SystemExit('Output is not a little-endian AArch64 ELF64 library.')
        phoff=struct.unpack_from('<Q',b,32)[0];size,count=struct.unpack_from('<HH',b,54)
        loads=[]
        for i in range(count):
            pos=phoff+i*size
            if struct.unpack_from('<I',b,pos)[0]==1:loads.append(struct.unpack_from('<Q',b,pos+48)[0])
        if not loads or min(loads)<16384:raise SystemExit('ARM64 ELF load segments are not 16 KiB aligned.')
        return {'abi':abi,'class':'ELF64','machine':'AArch64','load_segment_alignment':loads}
    if abi=='armeabi-v7a':
        if b[:6]!=b'\x7fELF\x01\x01' or struct.unpack_from('<H',b,18)[0]!=40:
            raise SystemExit('Output is not a little-endian ARMv7a ELF32 library.')
        phoff=struct.unpack_from('<I',b,28)[0];size,count=struct.unpack_from('<HH',b,42)
        loads=[]
        for i in range(count):
            pos=phoff+i*size
            if struct.unpack_from('<I',b,pos)[0]==1:loads.append(struct.unpack_from('<I',b,pos+28)[0])
        if not loads or min(loads)<4096:raise SystemExit('ARMv7a ELF load segments are not 4 KiB aligned.')
        return {'abi':abi,'class':'ELF32','machine':'ARM','load_segment_alignment':loads}
    raise SystemExit('Unsupported ABI: '+abi)

def locate(args):
    sdk=args.sdk or Path(os.environ.get('ANDROID_HOME') or os.environ.get('ANDROID_SDK_ROOT') or '/usr/local/lib/android/sdk')
    ndk=args.ndk or Path(os.environ.get('ANDROID_NDK_HOME') or sdk/'ndk/27.2.12479018')
    if not (ndk/'build/cmake/android.toolchain.cmake').exists():raise SystemExit('NDK r27c missing; set ANDROID_NDK_HOME or --ndk.')
    if args.build_tools:tools=args.build_tools
    else:
        available=[p for p in (sdk/'build-tools').glob('*') if (p/'aapt2').is_file()]
        if not available:raise SystemExit('Android SDK build-tools missing.')
        tools=max(available,key=lambda p:tuple(int(x) for x in re.findall(r'\d+',p.name)))
    platform=args.platform_jar or sdk/'platforms/android-35/android.jar'
    if not platform.is_file():raise SystemExit('Android 35 platform android.jar missing.')
    for name in ['aapt2','zipalign','lib/apksigner.jar']:
        if not (tools/name).is_file():raise SystemExit('Missing Android build tool: '+name)
    return ndk.resolve(),tools.resolve(),platform.resolve()

def build(args):
    ndk,tools,platform=locate(args)
    output=args.output.resolve();output.mkdir(parents=True,exist_ok=True)
    builddir=args.build_dir.resolve()
    abis=tuple(args.abis) if args.abis else DEFAULT_ABIS
    if not (ROOT/'assets/world.bin').exists():raise SystemExit('Converted assets missing; run import_assets.py first.')
    strip=ndk/'toolchains/llvm/prebuilt/linux-x86_64/bin/llvm-strip'
    libraries={}
    abi_infos={}
    for abi in abis:
        abi_build=builddir/abi
        cmake_cmd=[
            'cmake','-S',ROOT,'-B',abi_build,'-G','Ninja',
            '-DCMAKE_TOOLCHAIN_FILE='+str(ndk/'build/cmake/android.toolchain.cmake'),
            '-DANDROID_ABI='+abi,'-DANDROID_PLATFORM=android-26','-DANDROID_STL=c++_static',
            '-DCMAKE_BUILD_TYPE=Release','-Wno-deprecated'
        ]
        if abi=='arm64-v8a':
            cmake_cmd.append('-DANDROID_SUPPORT_FLEXIBLE_PAGE_SIZES=ON')
        elif abi=='armeabi-v7a':
            cmake_cmd.append('-DANDROID_ARM_NEON=TRUE')
        run(*cmake_cmd)
        run('cmake','--build',abi_build,'--parallel',str(args.jobs))
        abi_out=output/abi;abi_out.mkdir(parents=True,exist_ok=True)
        library=abi_out/'libextremenative.so'
        shutil.copyfile(abi_build/'libextremenative.so',library)
        run(strip,'--strip-unneeded',library)
        abi_infos[abi]=elf_info(library,abi)
        abi_infos[abi]['library_sha256']=hashlib.sha256(library.read_bytes()).hexdigest()
        libraries[abi]=library
    if 'arm64-v8a' in libraries:
        shutil.copyfile(libraries['arm64-v8a'],output/'libextremenative.so')
    with tempfile.TemporaryDirectory(prefix='extreme-package-') as temp:
        temp=Path(temp);unsigned=temp/'unsigned.apk';aligned=temp/'aligned.apk'
        res_zip=temp/'res.zip'
        link_cmd=[tools/'aapt2','link','-I',platform,'--manifest',ROOT/'android/AndroidManifest.xml','-A',ROOT/'assets','-o',unsigned]
        if (ROOT/'android/res').is_dir():
            run(tools/'aapt2','compile','--dir',ROOT/'android/res','-o',res_zip)
            link_cmd.extend(['-R',res_zip])
        run(*link_cmd)
        with zipfile.ZipFile(unsigned,'a') as apk:
            for abi in abis:
                apk.write(libraries[abi],f'lib/{abi}/libextremenative.so',compress_type=zipfile.ZIP_STORED)
        run(tools/'zipalign','-P','16','-f','4',unsigned,aligned)
        key=temp/'signing.keystore'
        if os.environ.get('SIGNING_KEYSTORE_BASE64'):
            key.write_bytes(base64.b64decode(os.environ['SIGNING_KEYSTORE_BASE64'],validate=True))
            alias=os.environ.get('SIGNING_KEY_ALIAS','')
            if not alias or not os.environ.get('SIGNING_STORE_PASSWORD') or not os.environ.get('SIGNING_KEY_PASSWORD'):
                raise SystemExit('Keystore supplied without all signing secrets.')
            signing='provided_key'
        else:
            shutil.copy2(ROOT/'android/test.keystore',key);alias='androiddebugkey'
            os.environ['SIGNING_STORE_PASSWORD']='android';os.environ['SIGNING_KEY_PASSWORD']='android'
            signing='public_development_key'
        apk=output/'ExtremeNative-0.24.0-arm64-armv7a.apk'
        signer=['java','-jar',tools/'lib/apksigner.jar']
        run(*signer,'sign','--ks',key,'--ks-key-alias',alias,'--ks-pass','env:SIGNING_STORE_PASSWORD',
            '--key-pass','env:SIGNING_KEY_PASSWORD','--v4-signing-enabled','false','--out',apk,aligned)
        run(*signer,'verify','--verbose',apk)
        run(tools/'zipalign','-c','-P','16','4',apk)
        expected_native=sorted(f'lib/{abi}/libextremenative.so' for abi in abis)
        with zipfile.ZipFile(apk) as z:
            native=sorted(n for n in z.namelist() if n.endswith('.so'))
            if native!=expected_native:raise SystemExit(f'Unexpected native payload: {native}')
            for abi in abis:
                assert z.read(f'lib/{abi}/libextremenative.so')==libraries[abi].read_bytes()
            assert 'assets/world.bin' in z.namelist()
            assert not any(n.endswith('.dll') or 'libunity' in n or 'libmono' in n for n in z.namelist())
        info={'version':'0.24.0','package':'com.eren.extremenative','abis':list(abis),
              'libraries':abi_infos,'unity_required':False,'signing':signing,
              'apk_sha256':hashlib.sha256(apk.read_bytes()).hexdigest(),
              'device_runtime_test':'NOT_RUN',
              'multiplayer_scope':'LAN: 1 host + 3 clients; client-authoritative 120 Hz + host-seeded local NPCs'}
        (output/'build-info.json').write_text(json.dumps(info,indent=2))
        print(f'Built {", ".join(abis)} APK and shared libraries. Unity native code is absent.')

if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('--sdk',type=Path);p.add_argument('--ndk',type=Path)
    p.add_argument('--build-tools',type=Path);p.add_argument('--platform-jar',type=Path)
    p.add_argument('--build-dir',type=Path,default=ROOT/'build/android');p.add_argument('--output',type=Path,default=ROOT/'dist')
    p.add_argument('--abis',nargs='+',default=list(DEFAULT_ABIS))
    p.add_argument('--jobs',type=int,default=2);build(p.parse_args())
