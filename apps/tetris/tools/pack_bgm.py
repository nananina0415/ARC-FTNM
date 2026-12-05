"""MIDI 재생 이벤트와 OPL3 악기 데이터를 C 헤더로 만든다."""

import argparse
import struct
from pathlib import Path


class Reader:
    def __init__(self, data):
        self.data = data
        self.position = 0

    def take(self, size):
        end = self.position + size
        if end > len(self.data):
            raise ValueError("잘린 MIDI 데이터")
        block = self.data[self.position:end]
        self.position = end
        return block

    def byte(self):
        return self.take(1)[0]

    def variable(self):
        value = 0
        for _ in range(4):
            byte = self.byte()
            value = (value << 7) | (byte & 127)
            if byte < 128:
                return value
        raise ValueError("잘못된 MIDI 가변 길이 값")

    def chunk(self, signature):
        if self.take(4) != signature:
            raise ValueError(f"MIDI 청크가 없습니다: {signature!r}")
        return self.take(int.from_bytes(self.take(4), "big"))


def read_track(data):
    track = Reader(data)
    tick = 0
    running_status = 0
    while track.position < len(data):
        tick += track.variable()
        first = track.byte()
        if first == 0xFF:
            running_status = 0
            meta = track.byte()
            value = track.take(track.variable())
            if meta == 0x2F and not value:
                yield tick, "end", 0
                return
            if meta == 0x51:
                if len(value) != 3 or not any(value):
                    raise ValueError("잘못된 MIDI 템포")
                yield tick, "tempo", int.from_bytes(value, "big")
            continue
        if first in (0xF0, 0xF7):
            running_status = 0
            track.take(track.variable())
            continue
        if first >= 0x80:
            running_status = first
            first = track.byte()
        if not 0x80 <= running_status < 0xF0:
            raise ValueError("잘못된 MIDI 채널 메시지")
        second = 0 if running_status >> 4 in (0xC, 0xD) else track.byte()
        if first >= 128 or second >= 128:
            raise ValueError("잘못된 MIDI 메시지 데이터")
        yield tick, "message", running_status | (first << 8) | (second << 16)
    raise ValueError("MIDI 트랙 끝 이벤트가 없습니다")


def pack_midi(data):
    reader = Reader(data)
    header = reader.chunk(b"MThd")
    if len(header) < 6:
        raise ValueError("잘못된 MIDI 헤더")
    format_, tracks, division = struct.unpack_from(">HHH", header)
    if format_ not in (0, 1) or not 0 < division < 0x8000 or not tracks or (format_ == 0 and tracks != 1):
        raise ValueError("PPQN 시간 단위의 MIDI 형식 0·1만 지원합니다")
    events = []
    for _ in range(tracks):
        events.extend(read_track(reader.chunk(b"MTrk")))
    events.sort(key=lambda event: event[0])

    tempo = 500_000
    previous_tick = elapsed = track_end = last_note = 0
    messages = []
    active = [set() for _ in range(16)]
    sustained = [set() for _ in range(16)]
    pedal = [False] * 16
    for tick, kind, value in events:
        elapsed += (tick - previous_tick) * tempo
        previous_tick = tick
        time_us = elapsed // division
        if kind == "tempo":
            tempo = value
            continue
        if kind == "end":
            track_end = time_us
            continue
        messages.append((time_us, value))
        channel = value & 15
        command = value & 0xF0
        key = (value >> 8) & 127
        velocity = (value >> 16) & 127
        if command == 0x90 and velocity:
            active[channel].add(key)
            sustained[channel].discard(key)
            last_note = time_us
        elif command in (0x80, 0x90) and key in active[channel]:
            active[channel].remove(key)
            if pedal[channel]:
                sustained[channel].add(key)
            last_note = time_us
        elif command == 0xB0 and key in (64, 120, 121, 123):
            if key in (120, 123) and (active[channel] or sustained[channel]):
                last_note = time_us
                if key == 123 and pedal[channel]:
                    sustained[channel].update(active[channel])
                else:
                    sustained[channel].clear()
                active[channel].clear()
            if key in (64, 121):
                pedal[channel] = key == 64 and velocity >= 64
                if not pedal[channel] and sustained[channel]:
                    last_note = time_us
                    sustained[channel].clear()
    if not messages or not 0 < track_end <= 0xFFFFFFFF:
        raise ValueError("MIDI 재생 길이가 유효하지 않습니다")
    note_end = track_end if not last_note or any(active) or any(sustained) else last_note
    lines = [f"#define BGM_TRACK_END_US {track_end}u", f"#define BGM_NOTE_END_US {note_end}u",
             "static const struct bgm_event bgm_events[] = {"]
    lines.extend(f"    {{{time_us}u, 0x{message:06x}u}}," for time_us, message in messages)
    return "\n".join(lines + ["};", ""])


def pack_opl_bank(data):
    signature, count, table = struct.unpack_from("<4sII", data)
    if signature not in (b"IWAD", b"PWAD") or table + 16 * count > len(data):
        raise ValueError("잘못된 WAD 디렉터리")
    for index in range(count):
        offset, length, name = struct.unpack_from("<II8s", data, table + 16 * index)
        if name.rstrip(b"\0") != b"GENMIDI":
            continue
        bank = data[offset:offset + length]
        if not bank.startswith(b"#OPL_II#") or len(bank) != length:
            raise ValueError("잘못된 GENMIDI 악기 데이터")
        lines = ["static const unsigned char bgm_opl_bank[] = {"]
        for start in range(0, length, 16):
            lines.append("    " + ", ".join(f"0x{value:02x}" for value in bank[start:start + 16]) + ",")
        return "\n".join(lines + ["};", ""])
    raise ValueError("WAD에 GENMIDI 악기 데이터가 없습니다")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("header", type=Path)
    parser.add_argument("--opl-bank", action="store_true")
    args = parser.parse_args()
    try:
        pack = pack_opl_bank if args.opl_bank else pack_midi
        args.header.write_text(pack(args.source.read_bytes()), encoding="utf-8")
    except (ValueError, OSError, struct.error) as error:
        parser.exit(1, f"{args.source}: {error}\n")


if __name__ == "__main__":
    main()
