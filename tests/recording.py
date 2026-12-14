"""Prepare synthetic media or check the actual OBS recording."""
import subprocess
import sys
from pathlib import Path

ffmpeg, directory, mode = sys.argv[1:]
root = Path(directory)


def run(*args):
    return subprocess.check_output([ffmpeg, "-v", "error", *args])


if mode == "prepare":
    (root / "images").mkdir(parents=True)
    (root / "audio").mkdir()
    run("-f", "lavfi", "-i", "color=red:s=160x160", "-frames:v", "1", root / "images/card.png")
    run("-f", "lavfi", "-i", "sine=frequency=880:duration=2", root / "audio/a.wav")
    (root / "main.js").write_text("""
captionStyle({size:48,color:"#FFFFFF",position:{x:640,y:600}});
const card=image("images/card.png");
card.position(100,100);
card.show();
wait(.6);
card.moveTo(940,100,1);
say("audio/a.wav","Broadcascript");
wait(.5);
""", encoding="utf-8")
elif mode == "verify":
    recording, = root.glob("*.mkv")
    frames = run("-i", recording, "-vf", "fps=10,scale=128:72", "-pix_fmt", "rgb24", "-f", "rawvideo", "-")
    audio = run("-i", recording, "-map", "0:a:0", "-ac", "1", "-ar", "8000", "-f", "u8", "-")
    size = 128 * 72 * 3
    positions = []
    subtitles = []
    for offset in range(0, len(frames), size):
        frame = frames[offset:offset + size]
        red = [x for x in range(128) if frame[(18*128+x)*3] > 160 and frame[(18*128+x)*3+1] < 70]
        if len(red) >= 10:
            positions.append(sum(red)/len(red))
        subtitles.append(sum(v > 100 for v in frame[48*128*3::3]) > 20)
    if not positions or not (positions[0] < 30 and positions[-1] > 90 and any(35 < p < 85 for p in positions)):
        raise SystemExit(f"Missing card motion: {positions}")
    if sum(subtitles) < 10 or all(subtitles):
        raise SystemExit(f"Missing caption transition: {subtitles}")
    if sum(abs(v-128) > 5 for v in audio) < 4000:
        raise SystemExit("Missing narration")
    print("Verified recorded movement, captions and narration")
else:
    raise SystemExit("Unknown mode")
