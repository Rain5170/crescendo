#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Generate test media and 1000-track stress library in E:\crescendo_testdata."""

import math
import os
import shutil
import struct
import subprocess
import sys
import wave

import numpy as np
from mutagen.apev2 import APEv2, APETextValue
from mutagen.flac import FLAC, Picture
from mutagen.id3 import ID3, APIC, TALB, TCON, TDRC, TIT2, TPE1, TRCK, TXXX
from mutagen.mp4 import MP4, MP4Cover

FFMPEG = r"D:\Tools\ffmpeg\bin\ffmpeg.exe"
OUT = sys.argv[1] if len(sys.argv) > 1 else r"E:\crescendo_testdata"


def run_ffmpeg(args):
    r = subprocess.run([FFMPEG, "-y", "-hide_banner", "-loglevel", "error"] + args,
                       capture_output=True, text=True)
    if r.returncode != 0:
        raise RuntimeError(f"ffmpeg failed: {args}\n{r.stderr}")


def write_wav_pcm16(path, samples_f, sr=44100, channels=2):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    clipped = np.clip(samples_f, -1.0, 0.999969)
    pcm = (clipped * 32767.0).astype("<i2")
    with wave.open(path, "wb") as wf:
        wf.setnchannels(channels)
        wf.setsampwidth(2)
        wf.setframerate(sr)
        wf.writeframes(pcm.tobytes())


def make_sine(dur_s, freq_l=440.0, freq_r=554.37, sr=44100, amp=0.5):
    n = int(dur_s * sr)
    t = np.arange(n, dtype=np.float64) / sr
    l = amp * np.sin(2.0 * math.pi * freq_l * t)
    r = amp * np.sin(2.0 * math.pi * freq_r * t)
    return np.column_stack([l, r])


def make_cover_png(color_rgb):
    # Minimal valid 64x64 RGB PNG using zlib/struct (no PIL needed)
    import zlib
    w, h = 64, 64
    r, g, b = color_rgb
    row = b"\x00" + bytes([r, g, b]) * w
    raw = row * h

    def chunk(tag, data):
        crc = zlib.crc32(tag + data) & 0xFFFFFFFF
        return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", crc)

    ihdr = struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0)
    return (b"\x89PNG\r\n\x1a\n" +
            chunk(b"IHDR", ihdr) +
            chunk(b"IDAT", zlib.compress(raw, 6)) +
            chunk(b"IEND", b""))


def make_id3v1(title, artist, album, year="2024"):
    def f30(s):
        b = s.encode("gbk", errors="replace")[:30]
        return b + b"\x00" * (30 - len(b))
    return b"TAG" + f30(title) + f30(artist) + f30(album) + year.encode("ascii")[:4].ljust(4, b"\x00") + b"\x00" * 30 + b"\x0c"


def main():
    print("Generating test media in", OUT)
    os.makedirs(OUT, exist_ok=True)
    dec_dir = os.path.join(OUT, "decoders")
    gap_dir = os.path.join(OUT, "gapless")
    bad_dir = os.path.join(OUT, "corrupt")
    tag_dir = os.path.join(OUT, "tags")
    lib_dir = os.path.join(OUT, "lib1000")
    for d in (dec_dir, gap_dir, bad_dir, tag_dir, lib_dir):
        os.makedirs(d, exist_ok=True)

    # 1. Decoder test suite
    sine2 = make_sine(2.0, 440.0, 660.0, 44100, 0.5)
    wav16 = os.path.join(dec_dir, "wav_16_44k.wav")
    write_wav_pcm16(wav16, sine2, 44100, 2)

    wav24 = os.path.join(dec_dir, "wav_24_48k.wav")
    run_ffmpeg(["-i", wav16, "-ar", "48000", "-c:a", "pcm_s24le", wav24])

    flac16 = os.path.join(dec_dir, "flac_16_44k.flac")
    run_ffmpeg(["-i", wav16, "-c:a", "flac", flac16])

    flac24 = os.path.join(dec_dir, "flac_24_96k.flac")
    run_ffmpeg(["-i", wav16, "-ar", "96000", "-sample_fmt", "s32", "-c:a", "flac", flac24])

    mp3_cbr = os.path.join(dec_dir, "mp3_cbr128.mp3")
    run_ffmpeg(["-i", wav16, "-c:a", "libmp3lame", "-b:a", "128k", mp3_cbr])

    mp3_vbr = os.path.join(dec_dir, "mp3_vbr_v2.mp3")
    run_ffmpeg(["-i", wav16, "-c:a", "libmp3lame", "-q:a", "2", mp3_vbr])

    mp3_mono = os.path.join(dec_dir, "mp3_mono_22k.mp3")
    run_ffmpeg(["-i", wav16, "-ac", "1", "-ar", "22050", "-c:a", "libmp3lame", "-b:a", "64k", mp3_mono])

    m4a_aac = os.path.join(dec_dir, "aac_lc.m4a")
    run_ffmpeg(["-i", wav16, "-c:a", "aac", "-b:a", "128k", m4a_aac])

    # 2. Gapless chirp split into 3 parts
    sr = 44100
    n_total = sr * 6
    t = np.arange(n_total, dtype=np.float64) / sr
    # Phase-continuous chirp 150 Hz -> 2400 Hz
    phase = 2.0 * math.pi * (150.0 * t + 0.5 * (2250.0 / 6.0) * t * t)
    chirp = np.column_stack([0.5 * np.sin(phase), 0.5 * np.sin(phase + 0.3)])
    write_wav_pcm16(os.path.join(gap_dir, "gapless_full.wav"), chirp, sr, 2)
    for part in range(3):
        seg = chirp[part * sr * 2 : (part + 1) * sr * 2]
        w_p = os.path.join(gap_dir, f"gapless_{part+1:02d}.wav")
        write_wav_pcm16(w_p, seg, sr, 2)
        run_ffmpeg(["-i", w_p, "-c:a", "flac", os.path.join(gap_dir, f"gapless_{part+1:02d}.flac")])
        run_ffmpeg(["-i", w_p, "-c:a", "libmp3lame", "-q:a", "2", os.path.join(gap_dir, f"gapless_{part+1:02d}.mp3")])

    # 3. Corrupt files
    open(os.path.join(bad_dir, "zero.mp3"), "wb").close()
    with open(mp3_cbr, "rb") as f:
        open(os.path.join(bad_dir, "truncated.mp3"), "wb").write(f.read(200))
    rng = np.random.default_rng(42)
    open(os.path.join(bad_dir, "garbage.mp3"), "wb").write(rng.bytes(8192))
    open(os.path.join(bad_dir, "garbage.flac"), "wb").write(rng.bytes(8192))
    shutil.copy2(wav16, os.path.join(bad_dir, "fake_wav.mp3"))

    # 4. Tag stress set
    base_mp3 = os.path.join(dec_dir, "mp3_cbr128.mp3")
    png_blue = make_cover_png((30, 120, 210))
    png_orange = make_cover_png((235, 115, 20))

    # ID3v1 GBK only
    p_v1 = os.path.join(tag_dir, "id3v1_gbk.mp3")
    shutil.copy2(base_mp3, p_v1)
    try:
        ID3(p_v1).delete(p_v1)
    except Exception:
        pass
    with open(p_v1, "ab") as f:
        f.write(make_id3v1("晴天", "周杰伦", "叶惠美", "2003"))

    # ID3v2.3 with raw GBK bytes written into encoding=0 (Latin1) frames
    p_gbk23 = os.path.join(tag_dir, "id3v23_gbk_in_latin1.mp3")
    shutil.copy2(base_mp3, p_gbk23)
    def build_v23_frame(fid, text_gbk):
        payload = b"\x00" + text_gbk.encode("gbk")
        return fid.encode("ascii") + struct.pack(">I", len(payload)) + b"\x00\x00" + payload
    frames_raw = (build_v23_frame("TIT2", "浮夸") +
                  build_v23_frame("TPE1", "陈奕迅") +
                  build_v23_frame("TALB", "U87"))
    sz = len(frames_raw)
    ss = bytes([(sz >> 21) & 0x7f, (sz >> 14) & 0x7f, (sz >> 7) & 0x7f, sz & 0x7f])
    with open(base_mp3, "rb") as src_f:
        raw_audio = src_f.read()
    with open(p_gbk23, "wb") as out_f:
        out_f.write(b"ID3\x03\x00\x00" + ss + frames_raw + raw_audio)

    # ID3v2.4 UTF-8 + ReplayGain TXXX
    p_v24 = os.path.join(tag_dir, "id3v24_utf8.mp3")
    shutil.copy2(base_mp3, p_v24)
    t24 = ID3()
    t24.add(TIT2(encoding=3, text="夜曲"))
    t24.add(TPE1(encoding=3, text="周杰伦"))
    t24.add(TALB(encoding=3, text="十一月的萧邦"))
    t24.add(TCON(encoding=3, text="Pop"))
    t24.add(TDRC(encoding=3, text="2005"))
    t24.add(TRCK(encoding=3, text="1/12"))
    t24.add(TXXX(encoding=3, desc="REPLAYGAIN_TRACK_GAIN", text="-4.5 dB"))
    t24.add(TXXX(encoding=3, desc="REPLAYGAIN_TRACK_PEAK", text="0.95"))
    t24.save(p_v24, v2_version=4)

    # ID3v2.3 UTF-16 + cover
    p_u16 = os.path.join(tag_dir, "id3v23_utf16.mp3")
    shutil.copy2(base_mp3, p_u16)
    t16 = ID3()
    t16.add(TIT2(encoding=1, text="红豆"))
    t16.add(TPE1(encoding=1, text="王菲"))
    t16.add(TALB(encoding=1, text="唱游"))
    t16.add(APIC(encoding=3, mime="image/png", type=3, desc="Cover", data=png_orange))
    t16.save(p_u16, v2_version=3)

    # 5 MB oversized APIC
    p_big = os.path.join(tag_dir, "id3_big_apic.mp3")
    shutil.copy2(base_mp3, p_big)
    tb = ID3()
    tb.add(TIT2(encoding=3, text="Big Cover Track"))
    tb.add(TPE1(encoding=3, text="Tester"))
    tb.add(APIC(encoding=3, mime="image/png", type=3, desc="Huge", data=png_blue + b"\x00" * (5 * 1024 * 1024)))
    tb.save(p_big, v2_version=3)

    # FLAC VorbisComment + PICTURE + ReplayGain
    p_fl = os.path.join(tag_dir, "flac_vc_cover.flac")
    shutil.copy2(flac16, p_fl)
    fl = FLAC(p_fl)
    fl["TITLE"] = "富士山下"
    fl["ARTIST"] = "陈奕迅"
    fl["ALBUM"] = "What's Going On...?"
    fl["GENRE"] = "Cantopop"
    fl["DATE"] = "2006"
    fl["TRACKNUMBER"] = "3"
    fl["REPLAYGAIN_TRACK_GAIN"] = "-3.2 dB"
    pic = Picture()
    pic.type = 3
    pic.mime = "image/png"
    pic.data = png_blue
    fl.add_picture(pic)
    fl.save()

    # M4A tags + covr
    p_m4a = os.path.join(tag_dir, "m4a_tags.m4a")
    shutil.copy2(m4a_aac, p_m4a)
    mp4 = MP4(p_m4a)
    mp4["\xa9nam"] = ["七里香"]
    mp4["\xa9ART"] = ["周杰伦"]
    mp4["\xa9alb"] = ["七里香"]
    mp4["\xa9day"] = ["2004"]
    mp4["covr"] = [MP4Cover(png_orange, imageformat=MP4Cover.FORMAT_PNG)]
    mp4.save()

    # APEv2 tag at EOF
    p_ape = os.path.join(tag_dir, "ape_tag.mp3")
    shutil.copy2(base_mp3, p_ape)
    ap = APEv2()
    ap["Title"] = APETextValue("APE 标题", 0)
    ap["Artist"] = APETextValue("APE 歌手", 0)
    ap["Album"] = APETextValue("APE 专辑", 0)
    ap.save(p_ape)

    # Filename fallback
    shutil.copy2(base_mp3, os.path.join(tag_dir, "陈奕迅 - 十年.mp3"))

    # LRC samples (UTF-8 and GBK)
    lrc_txt = "[00:00.00]测试歌词第一行\n[00:01.00]测试歌词第二行\n[00:01.80]测试歌词结束\n"
    open(os.path.join(tag_dir, "id3v24_utf8.lrc"), "wb").write(lrc_txt.encode("utf-8"))
    open(os.path.join(tag_dir, "id3v1_gbk.lrc"), "wb").write(lrc_txt.encode("gbk"))

    # 5. 1000-track stress library (20 albums x 50 short tracks, fast template copy + ID3 patch)
    tiny_wav = os.path.join(OUT, "_tiny.wav")
    write_wav_pcm16(tiny_wav, make_sine(0.25, 523.25, 659.25, 44100, 0.3), 44100, 2)
    tiny_mp3 = os.path.join(OUT, "_tiny.mp3")
    run_ffmpeg(["-i", tiny_wav, "-c:a", "libmp3lame", "-b:a", "128k", tiny_mp3])
    with open(tiny_mp3, "rb") as f:
        tiny_mp3_bytes = f.read()

    # Build 20 album folders
    for a in range(20):
        art = f"艺术家_{a // 4:02d}"
        alb = f"测试专辑_{a:02d}"
        adir = os.path.join(lib_dir, art, alb)
        os.makedirs(adir, exist_ok=True)
        cov = make_cover_png(((a * 37) % 200 + 30, (a * 71) % 200 + 30, (a * 113) % 200 + 30))
        open(os.path.join(adir, "cover.jpg"), "wb").write(cov)
        for tr in range(50):
            tp = os.path.join(adir, f"{tr+1:02d}_曲目_{a}_{tr}.mp3")
            if not os.path.exists(tp):
                with open(tp, "wb") as out_f:
                    out_f.write(tiny_mp3_bytes)
                tg = ID3()
                tg.add(TIT2(encoding=3, text=f"测试歌曲 {a:02d}-{tr+1:02d}"))
                tg.add(TPE1(encoding=3, text=art))
                tg.add(TALB(encoding=3, text=alb))
                tg.add(TCON(encoding=3, text=["Pop", "Rock", "Classical", "Jazz"][a % 4]))
                tg.add(TDRC(encoding=3, text=str(2005 + a)))
                tg.add(TRCK(encoding=3, text=str(tr + 1)))
                if tr == 0:
                    tg.add(APIC(encoding=3, mime="image/png", type=3, desc="Cover", data=cov))
                tg.save(tp, v2_version=3)

    # CUE + FLAC整轨
    cue_dir = os.path.join(lib_dir, "CUE_Album")
    os.makedirs(cue_dir, exist_ok=True)
    shutil.copy2(os.path.join(gap_dir, "gapless_full.wav"), os.path.join(cue_dir, "album_cue.wav"))
    run_ffmpeg(["-i", os.path.join(cue_dir, "album_cue.wav"), "-c:a", "flac", os.path.join(cue_dir, "album_cue.flac")])
    os.remove(os.path.join(cue_dir, "album_cue.wav"))
    cue_txt = (
        'PERFORMER "CUE 演奏者"\n'
        'TITLE "CUE 测试专辑"\n'
        'FILE "album_cue.flac" WAVE\n'
        '  TRACK 01 AUDIO\n'
        '    TITLE "乐章一"\n'
        '    INDEX 01 00:00:00\n'
        '  TRACK 02 AUDIO\n'
        '    TITLE "乐章二"\n'
        '    INDEX 01 00:02:00\n'
        '  TRACK 03 AUDIO\n'
        '    TITLE "乐章三"\n'
        '    INDEX 01 00:04:00\n'
    )
    open(os.path.join(cue_dir, "album_cue.cue"), "wb").write(cue_txt.encode("utf-8"))

    # M3U8 playlist
    m3u = "#EXTM3U\n#EXTINF:2,Gapless 01\n..\\gapless\\gapless_01.flac\n#EXTINF:2,Gapless 02\n..\\gapless\\gapless_02.flac\n"
    open(os.path.join(lib_dir, "test_list.m3u8"), "wb").write(m3u.encode("utf-8"))

    for tmp in (tiny_wav, tiny_mp3):
        if os.path.exists(tmp):
            os.remove(tmp)

    print("Test media generation complete!")


if __name__ == "__main__":
    main()
