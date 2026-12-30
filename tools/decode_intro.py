"""Prepare the supplied Indeo 5 + PCM intro for bounded-memory native playback."""
from pathlib import Path
import struct
import sys


def chunks(data, depth=0):
    if depth > 6:
        raise ValueError("AVI nesting")
    pos = 0
    while pos < len(data):
        tag, size = struct.unpack_from("<4sI", data, pos)
        pos += 8
        if pos + size > len(data):
            raise ValueError("truncated chunk")
        part = data[pos:pos+size]
        if tag == b"LIST":
            yield from chunks(part[4:], depth+1)
        else:
            yield tag, part
        pos += size + size % 2


def convert(src, dst):
    import cv2
    data = src.read_bytes()
    if data[:4] != b"RIFF" or data[8:12] != b"AVI ":
        raise ValueError("expected AVI")
    parts = list(chunks(memoryview(data)[12:]))
    fmt = struct.pack("<HHIIHH", 1, 2, 22050, 88200, 4, 16)
    if (b"strf", fmt) not in parts:
        raise ValueError("expected stereo PCM")
    pcm = b"".join(b for k, b in parts if k == b"01wb")
    video = cv2.VideoCapture(str(src), cv2.CAP_FFMPEG)
    total = int(video.get(cv2.CAP_PROP_FRAME_COUNT))
    if total != 1632 or video.get(cv2.CAP_PROP_FPS) != 15 or abs(len(pcm)/88200-total/15) > 1:
        raise ValueError(f"unsupported intro or missing decoder ({total}, {len(pcm)})")
    tmp = dst.with_suffix(".partial")
    try:
        with tmp.open("wb") as out:
            out.write(struct.pack("<4sII", b"ATV1", total, len(pcm)))
            out.write(fmt + b"\0\0" + pcm)
            pts = 0
            previous = None
            while True:
                ok, frame = video.read()
                if not ok:
                    break
                stamp = round(video.get(cv2.CAP_PROP_POS_MSEC)*.015)
                if frame.shape != (480, 640, 3) or not pts <= stamp < total:
                    raise ValueError(f"invalid frame {stamp}")
                if stamp > pts:
                    if previous is None or stamp != pts+1:
                        raise ValueError("missing frames")
                    out.write(previous)
                previous = cv2.cvtColor(frame, cv2.COLOR_BGR2YUV_I420)
                out.write(previous)
                pts = stamp+1
            if pts == total-1:
                out.write(previous)
            elif pts != total:
                raise ValueError("incomplete video")
        tmp.replace(dst)
        print(f"{total} frames, {len(pcm)} PCM bytes")
    finally:
        video.release()
        tmp.unlink(missing_ok=True)


if __name__ == "__main__":
    convert(Path(sys.argv[1]), Path(sys.argv[2]))
