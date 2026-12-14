"""Recover original Coche1 engine sample as engine-neutral mono PCM, with no audio device."""
from pathlib import Path
import io,threading,wave
import numpy as np
from fmod_toolkit import fmod

def export_engine(importer,car,output):
    def silent_system(channels,flags):
        key=(channels,flags)
        if key not in fmod.SYSTEM_INSTANCES:
            system=fmod.pyfmodex.System();system.output=fmod.pyfmodex.enums.OUTPUTTYPE.NOSOUND
            system.init(channels,flags,None);fmod.SYSTEM_INSTANCES[key]=(system,threading.Lock())
        return fmod.SYSTEM_INSTANCES[key]
    fmod.get_pyfmodex_system_instance=silent_system
    original_decode=fmod.sound_to_wav
    def decode_root(sound,name,convert_pcm_float=True):
        if not sound.num_subsounds:return {name+'.wav':fmod.subsound_to_wav(sound,convert_pcm_float)}
        return original_decode(sound,name,convert_pcm_float)
    fmod.sound_to_wav=decode_root
    for obj in importer.env.objects:
        if obj.assets_file.name!=car or obj.type.name!='MonoBehaviour':continue
        d=importer.read(obj)
        if d.m_Script.read().m_ClassName!='CarSound':continue
        import struct
        file_id,path_id=struct.unpack_from('<ii',obj.get_raw_data(),32) # second PPtr, EngineAudio
        from UnityPy.classes import PPtr
        source=PPtr(m_FileID=file_id,m_PathID=path_id,assetsfile=obj.assets_file).read()
        audio=source.m_audioClip.read();samples=audio.samples
        data=next(iter(samples.values()))
        with wave.open(io.BytesIO(data)) as w:
            if w.getsampwidth()!=2:raise ValueError('Expected signed 16 bit source audio')
            pcm=np.frombuffer(w.readframes(w.getnframes()),dtype='<i2').reshape(-1,w.getnchannels()).mean(axis=1)
            rate=w.getframerate()
        positions=np.arange(int(len(pcm)*48000/rate))*rate/48000
        pcm=np.interp(positions,np.arange(len(pcm)),pcm).astype('<i2')
        (output/'engine.pcm').write_bytes(pcm.tobytes())
        return {'source_clip':audio.m_Name,'sample_rate':48000,'format':'signed PCM16 little endian mono','frames':len(pcm)}
    raise ValueError('CarSound missing')


def export_music(importer,output):
    audio=next(importer.read(o) for o in importer.env.objects if o.type.name=='AudioClip' and importer.read(o).m_Name=='Fifth_Street_Parade_Jam')
    data=next(iter(audio.samples.values()))
    with wave.open(io.BytesIO(data)) as w:
        if w.getsampwidth()!=2:raise ValueError('Expected PCM16 original music')
        pcm=np.frombuffer(w.readframes(w.getnframes()),dtype='<i2').reshape(-1,w.getnchannels()).mean(axis=1);rate=w.getframerate()
    positions=np.arange(int(len(pcm)*24000/rate))*rate/24000
    pcm=np.interp(positions,np.arange(len(pcm)),pcm).astype('<i2');(output/'music.pcm').write_bytes(pcm.tobytes())
    return {'source_clip':audio.m_Name,'sample_rate':24000,'channels':1,'frames':len(pcm)}
