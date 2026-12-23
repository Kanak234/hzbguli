"""
Encodes a directory of PNG frames into an H.264 MP4 using Blender's built-in FFmpeg encoder.
Usage:
  blender.exe --background --python Tools/blender/encode_video_ffmpeg.py -- <frames_dir> <out_mp4> <fps>
"""
import os
import sys
import bpy

def main():
    argv = sys.argv
    if "--" in argv:
        argv = argv[argv.index("--") + 1:]
    else:
        argv = []
    frames_dir = argv[0] if len(argv) > 0 else r"F:\Projects\HazaribaghGaliz\Temp\p1_video_frames"
    out_mp4    = argv[1] if len(argv) > 1 else r"F:\Projects\HazaribaghGaliz\Docs\screenshots\p1_demo_20s.mp4"
    fps        = int(argv[2]) if len(argv) > 2 else 10

    files = sorted([f for f in os.listdir(frames_dir) if f.lower().endswith(".png")])
    if not files:
        print(f"ERROR: No PNG frames found in {frames_dir}")
        sys.exit(1)

    print(f"Encoding {len(files)} frames from {frames_dir} @ {fps} fps -> {out_mp4}")
    os.makedirs(os.path.dirname(os.path.abspath(out_mp4)), exist_ok=True)

    scene = bpy.context.scene
    scene.view_settings.view_transform = 'Standard'
    scene.view_settings.look = 'None'
    scene.view_settings.exposure = 0.0
    scene.view_settings.gamma = 1.0
    scene.sequence_editor_clear()
    sed = scene.sequence_editor_create()

    # Load first frame to read resolution
    first_img = bpy.data.images.load(os.path.join(frames_dir, files[0]))
    w, h = first_img.size[0], first_img.size[1]
    bpy.data.images.remove(first_img)

    scene.render.resolution_x = w
    scene.render.resolution_y = h
    scene.render.resolution_percentage = 100
    scene.render.fps = fps
    scene.frame_start = 1
    scene.frame_end = len(files)

    strip = sed.strips.new_image(
        name="Frames",
        filepath=os.path.join(frames_dir, files[0]),
        channel=1,
        frame_start=1,
    )
    for fn in files[1:]:
        strip.elements.append(fn)

    # Blender 5.x FFmpeg output setup
    if hasattr(scene.render.image_settings, "media_type"):
        scene.render.image_settings.media_type = 'VIDEO'
    scene.render.image_settings.file_format = 'FFMPEG'
    scene.render.ffmpeg.format = 'MPEG4'
    scene.render.ffmpeg.codec = 'H264'
    scene.render.ffmpeg.constant_rate_factor = 'MEDIUM'
    scene.render.ffmpeg.ffmpeg_preset = 'GOOD'
    scene.render.filepath = out_mp4

    bpy.ops.render.render(animation=True)
    print(f"DONE: {out_mp4} ({os.path.getsize(out_mp4)} bytes)")

if __name__ == "__main__":
    main()
