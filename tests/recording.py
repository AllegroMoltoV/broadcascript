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
    (root / "videos").mkdir()
    run("-f", "lavfi", "-i", "color=magenta:s=100x60:r=30:d=4",
        "-f", "lavfi", "-i", "sine=frequency=1200:duration=4",
        "-c:v", "libx264", "-c:a", "aac", root / "videos/clip.mp4")
    run("-f", "lavfi", "-i", "color=red:s=160x160", "-frames:v", "1", root / "images/card.png")
    for name, color in [("a", "yellow"), ("b", "cyan"), ("half", "blue@0.5")]:
        run("-f", "lavfi", "-i", f"color={color}:s=80x80,format=rgba", "-frames:v", "1", root / f"images/{name}.png")
    run("-f", "lavfi", "-i", "sine=frequency=880:duration=2", root / "audio/a.wav")
    (root / "main.js").write_text("""
captionStyle({size:48,color:"#FFFFFF",position:{x:640,y:600}});
const cuts = ["a","b","half"].map(name => image("images/"+name+".png"));
for (const tile of cuts) tile.position(1160,0);
cuts[0].show();
for (let i=1; i<48; ++i) at(i/24, () => {
    cuts[(i-1)%2].hide();
    cuts[i%2].show();
});
at(2, () => cuts[1].hide());
at(2.3, () => cuts[2].show());
const clip = source("videos/clip.mp4");
at(.3, () => clip.position(400,300).scaleTo(2).volume(0).play());
at(2, () => clip.stop());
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
    frames = run("-i", recording, "-vf", "scale=128:72", "-fps_mode", "passthrough", "-pix_fmt", "rgb24", "-f", "rawvideo", "-")
    audio = run("-i", recording, "-map", "0:a:0", "-ac", "1", "-ar", "8000", "-f", "u8", "-")
    size = 128 * 72 * 3
    positions = []
    subtitles = []
    tiles = []
    movie = []
    for offset in range(0, len(frames), size):
        frame = frames[offset:offset + size]
        pixel = (4*128+120)*3
        tiles.append(tuple(frame[pixel:pixel+3]))
        # Inside the scaled rectangle but outside an unscaled 100x60 source.
        pixel = (39*128+56)*3
        r, g, b = frame[pixel:pixel+3]
        movie.append(r > 160 and g < 50 and b > 160)
        red = [x for x in range(128) if frame[(18*128+x)*3] > 160 and frame[(18*128+x)*3+1] < 70]
        if len(red) >= 10:
            positions.append(sum(red)/len(red))
        subtitles.append(sum(v > 100 for v in frame[48*128*3::3]) > 20)
    if not positions or not (positions[0] < 30 and positions[-1] > 90 and any(35 < p < 85 for p in positions)):
        raise SystemExit(f"Missing card motion: {positions}")
    # Both opaque tiles contain green. Keep every frame between the first and last cuts.
    visible = [i for i, (_, g, _) in enumerate(tiles) if g > 180]
    if len(visible) < 50 or visible[-1]-visible[0]+1 != len(visible):
        raise SystemExit(f"Missing frame during image cuts: {tiles}")
    tail = tiles[visible[-1]+1:]
    if sum(max(rgb) < 30 for rgb in tail[:10]) < 5 or sum(max(r,g) < 30 and 85 < b < 215 for r,g,b in tail) < 10:
        raise SystemExit(f"Expected a blank interval followed by translucent blue: {tail}")
    if sum(subtitles) < 30 or all(subtitles):
        raise SystemExit(f"Missing caption transition: {subtitles}")
    if not 42 <= sum(movie) <= 56 or any(movie[:4]) or any(movie[-15:]):
        raise SystemExit(f"Missing or mistimed MP4 playback: {movie}")
    if max(abs(v-128) for v in audio[3200:4400]) > 4:
        raise SystemExit("Muted video leaked into the recording")
    if sum(abs(v-128) > 5 for v in audio) < 4000:
        raise SystemExit("Missing narration")
    print("Verified motion, image cuts, transparency, muted MP4, captions and audio")
else:
    raise SystemExit("Unknown mode")
