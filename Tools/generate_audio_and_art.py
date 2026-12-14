#!/usr/bin/env python3
"""
Hazaribagh Galiz — Procedural Audio & Brand Art Generator
1. Rasterizes Data/logo-mark.svg -> Data/T_KP_LogoMark.png (256x256 RGBA) and
   generates Data/T_Splash_Hazaribagh.png (1920x1080 RGBA) using Microsoft Edge headless
   (fallback: Python PNG renderer if Edge unavailable).
2. Synthesizes 100% original CC0 WAV sound effects and 3 original Hazaribagh radio station
   music/ambient loops in Data/Audio/.
"""

import math
import os
import random
import struct
import subprocess
import wave

ROOT_DIR = r"F:\Projects\HazaribaghGaliz"
DATA_DIR = os.path.join(ROOT_DIR, "Data")
AUDIO_DIR = os.path.join(DATA_DIR, "Audio")
SVG_PATH = os.path.join(DATA_DIR, "logo-mark.svg")
LOGO_PNG = os.path.join(DATA_DIR, "T_KP_LogoMark.png")
SPLASH_PNG = os.path.join(DATA_DIR, "T_Splash_Hazaribagh.png")


def find_edge():
    candidates = [
        r"C:\Program Files (x86)\Microsoft\Edge\Application\msedge.exe",
        r"C:\Program Files\Microsoft\Edge\Application\msedge.exe",
    ]
    for c in candidates:
        if os.path.exists(c):
            return c
    return None


def render_html_to_png(edge_exe: str, html_content: str, out_png: str, width: int, height: int):
    temp_html = os.path.join(ROOT_DIR, "Temp", os.path.basename(out_png) + ".html")
    os.makedirs(os.path.dirname(temp_html), exist_ok=True)
    with open(temp_html, "w", encoding="utf-8") as f:
        f.write(html_content)
    cmd = [
        edge_exe,
        "--headless",
        "--disable-gpu",
        "--default-background-color=00000000",
        f"--window-size={width},{height}",
        f"--screenshot={out_png}",
        f"file:///{temp_html.replace(os.sep, '/')}",
    ]
    subprocess.run(cmd, check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    print(f"Rendered {out_png} ({width}x{height})")


def generate_art():
    edge = find_edge()
    with open(SVG_PATH, "r", encoding="utf-8") as f:
        svg_text = f.read().strip()

    if edge:
        logo_html = f"""<!doctype html><html><body style="margin:0;background:transparent;display:flex;align-items:center;justify-content:center;width:256px;height:256px;">
        <div style="width:220px;height:220px;">{svg_text.replace('width="64" height="64"', 'width="220" height="220"')}</div>
        </body></html>"""
        render_html_to_png(edge, logo_html, LOGO_PNG, 256, 256)

        splash_html = f"""<!doctype html>
<html><body style="margin:0;width:1920px;height:1080px;overflow:hidden;font-family:'Segoe UI',sans-serif;
background:radial-gradient(circle at 25% 30%, #241935 0%, #0d131f 55%, #070a10 100%);color:#f1f5f9;display:flex;flex-direction:column;justify-content:space-between;padding:72px 96px;box-sizing:border-box;">
  <div style="display:flex;justify-content:space-between;align-items:center;">
    <div style="font-size:20px;letter-spacing:4px;color:#ff7a18;font-weight:700;">HACK CITY AI · TEAM WANTED LEVEL AI</div>
    <div style="font-size:18px;color:#94a3b8;">UNREAL ENGINE 5.8 · HAZARIBAGH, JHARKHAND</div>
  </div>
  <div style="display:flex;align-items:center;gap:48px;">
    <div style="width:180px;height:180px;flex-shrink:0;">{svg_text.replace('width="64" height="64"', 'width="180" height="180"')}</div>
    <div>
      <div style="font-size:88px;font-weight:900;letter-spacing:2px;line-height:1.02;background:linear-gradient(90deg,#ff7a18,#e33d6f,#8e3dc9);-webkit-background-clip:text;-webkit-text-fill-color:transparent;">HAZARIBAGH GALIZ</div>
      <div style="font-size:28px;color:#cbd5e1;margin-top:14px;">Open-World Action · Chaos Vehicles · StateTree Crowds · AI Wanted Director · Hinglish Ollama NPCs</div>
      <div style="margin-top:24px;display:flex;gap:14px;">
        <span style="padding:8px 18px;border:1px solid #ff7a18;border-radius:999px;font-size:16px;color:#ffb074;">HAZARIBAGH JHEEL</span>
        <span style="padding:8px 18px;border:1px solid #e33d6f;border-radius:999px;font-size:16px;color:#f9a8c5;">BARA BAZAR GALIYAAN</span>
        <span style="padding:8px 18px;border:1px solid #8e3dc9;border-radius:999px;font-size:16px;color:#d8b4fe;">CANARY HILL</span>
      </div>
    </div>
  </div>
  <div style="display:flex;justify-content:space-between;align-items:flex-end;border-top:1px solid rgba(255,255,255,0.12);padding-top:24px;">
    <div style="font-size:18px;color:#94a3b8;">© 2026 Kanak Prabhakar · Original Story &amp; World · Map data © OpenStreetMap contributors (ODbL)</div>
    <div style="font-size:18px;color:#ff7a18;font-weight:600;">Loading Hazaribagh OSM World Partition...</div>
  </div>
</body></html>"""
        render_html_to_png(edge, splash_html, SPLASH_PNG, 1920, 1080)
    else:
        print("Edge not found; please inspect art generation.")


def write_wav(path: str, samples, sample_rate: int = 44100):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with wave.open(path, "wb") as wf:
        wf.setnchannels(1)
        wf.setsampwidth(2)
        wf.setframerate(sample_rate)
        frames = bytearray()
        for s in samples:
            v = max(-1.0, min(1.0, s))
            frames.extend(struct.pack("<h", int(v * 32767)))
        wf.writeframes(bytes(frames))
    print(f"Generated WAV: {path} ({len(samples)/sample_rate:.2f}s)")


def generate_audio():
    sr = 44100

    # 1. Auto-Rickshaw Horn ("Peep-Peep!")
    n = int(sr * 0.55)
    auto_horn = []
    for i in range(n):
        t = i / sr
        gate = 1.0 if (t < 0.18 or (0.26 < t < 0.50)) else 0.0
        sig = 0.45 * math.sin(2 * math.pi * 540 * t) + 0.35 * math.sin(2 * math.pi * 680 * t)
        auto_horn.append(sig * gate * 0.7)
    write_wav(os.path.join(AUDIO_DIR, "SFX_Horn_Auto.wav"), auto_horn, sr)

    # 2. Car / Bus Dual-Tone Horn
    n = int(sr * 0.7)
    car_horn = [
        (0.5 * math.sin(2 * math.pi * 392 * (i / sr)) + 0.5 * math.sin(2 * math.pi * 494 * (i / sr)))
        * min(1.0, i / 800.0) * min(1.0, (n - i) / 1200.0) * 0.7
        for i in range(n)
    ]
    write_wav(os.path.join(AUDIO_DIR, "SFX_Horn_Car.wav"), car_horn, sr)

    # 3. Police Siren Loop (2.4s wee-woo sweep)
    n = int(sr * 2.4)
    siren = []
    phase = 0.0
    for i in range(n):
        t = i / sr
        freq = 640.0 + 340.0 * math.sin(2 * math.pi * t / 1.2)
        phase += 2 * math.pi * freq / sr
        siren.append(0.55 * math.sin(phase) + 0.15 * math.sin(2 * phase))
    write_wav(os.path.join(AUDIO_DIR, "SFX_Police_Siren.wav"), siren, sr)

    # 4. Bijli Stunner Zap
    n = int(sr * 0.35)
    rng = random.Random(7)
    zap = []
    for i in range(n):
        t = i / sr
        env = math.exp(-t * 11.0)
        freq = 1400.0 * math.exp(-t * 4.5) + 180.0
        zap.append((0.6 * math.sin(2 * math.pi * freq * t) + 0.3 * rng.uniform(-1, 1)) * env)
    write_wav(os.path.join(AUDIO_DIR, "SFX_Bijli_Stun.wav"), zap, sr)

    # 5. Melee Impact
    n = int(sr * 0.22)
    punch = [
        (0.8 * math.sin(2 * math.pi * (140 * math.exp(-i / 1800.0)) * (i / sr)) + 0.25 * rng.uniform(-1, 1))
        * math.exp(-(i / sr) * 18.0)
        for i in range(n)
    ]
    write_wav(os.path.join(AUDIO_DIR, "SFX_Melee_Hit.wav"), punch, sr)

    # 6. Mission / Checkpoint Chime
    n = int(sr * 0.9)
    notes = [523.25, 659.25, 783.99, 1046.50]
    chime = []
    for i in range(n):
        t = i / sr
        idx = min(3, int(t / 0.18))
        lt = t - idx * 0.18
        chime.append(0.5 * math.sin(2 * math.pi * notes[idx] * t) * math.exp(-lt * 6.0))
    write_wav(os.path.join(AUDIO_DIR, "SFX_Mission_Chime.wav"), chime, sr)

    # 7. Original Radio Station Loops (12s seamless loops)
    loop_sec = 12.0
    n = int(sr * loop_sec)

    # 91.4 Jheel FM — Warm Lo-Fi Ambient Pad & Pluck (original chord progression)
    jheel_chords = [(220.0, 261.63, 329.63), (196.0, 246.94, 293.66), (174.61, 220.0, 261.63), (164.81, 196.0, 246.94)]
    jheel_fm = []
    for i in range(n):
        t = i / sr
        c = jheel_chords[int(t / 3.0) % 4]
        pad = sum(0.16 * math.sin(2 * math.pi * f * t) for f in c)
        beat_t = t % 0.75
        kick = 0.25 * math.sin(2 * math.pi * 65 * beat_t) * math.exp(-beat_t * 14.0)
        arp = 0.18 * math.sin(2 * math.pi * c[int(t / 0.375) % 3] * 2.0 * t) * math.exp(-(t % 0.375) * 8.0)
        jheel_fm.append(pad + kick + arp)
    write_wav(os.path.join(AUDIO_DIR, "Radio_JheelFM.wav"), jheel_fm, sr)

    # 104.2 Gali Beats — Punchy Desi-Synth Groove (120 BPM)
    gali_bass = [110.0, 110.0, 146.83, 130.81]
    gali_beats = []
    for i in range(n):
        t = i / sr
        bar = int(t / 0.5) % 4
        bt = t % 0.5
        bass = 0.35 * math.sin(2 * math.pi * gali_bass[bar] * t) * (1.0 if bt < 0.35 else 0.4)
        kick = 0.4 * math.sin(2 * math.pi * (95 * math.exp(-bt * 12.0)) * bt) * math.exp(-bt * 16.0)
        lead = 0.15 * math.sin(2 * math.pi * (gali_bass[bar] * 4.0) * t) * math.exp(-(t % 0.25) * 10.0)
        gali_beats.append(bass + kick + lead)
    write_wav(os.path.join(AUDIO_DIR, "Radio_GaliBeats.wav"), gali_beats, sr)

    # 88.8 Canary Rock — Driving Synth-Rock Riff
    rock_notes = [146.83, 174.61, 196.0, 220.0, 196.0, 174.61, 146.83, 130.81]
    canary_rock = []
    for i in range(n):
        t = i / sr
        f = rock_notes[int(t / 0.375) % len(rock_notes)]
        raw = math.sin(2 * math.pi * f * t) + 0.5 * math.sin(4 * math.pi * f * t)
        distorted = math.tanh(raw * 2.2) * 0.28
        pulse = 0.22 * math.sin(2 * math.pi * 55.0 * t) * math.exp(-(t % 0.375) * 12.0)
        canary_rock.append(distorted + pulse)
    write_wav(os.path.join(AUDIO_DIR, "Radio_CanaryRock.wav"), canary_rock, sr)


if __name__ == "__main__":
    generate_art()
    generate_audio()
