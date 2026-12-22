"""Make the short sounds this project does not have from a bought pack: a swing, a shot, a cast, a blow that lands.

    python tools/generate_sounds.py            # write them
    python tools/generate_sounds.py --check    # compare the files with what this makes
    python tools/generate_sounds.py --measure  # print length, loudness and where the loudest moment is

TWENTY SMALL RECORDINGS, four of each because one file repeated three times a second is heard as a repeat, into `game/SourceArt/Sounds/`. `tools/generate_sound_assets.py` makes the engine's assets from
them. WHY OUR OWN (2026-12-22): no bought pack holds a swing, a shot or a cast, and the pack the first hit sound came from
does not allow its files to be read by an AI, so where its loudest moment lies could not be measured.

    SFX_SwingLight_   air moved by a one-handed weapon: a hiss that rises and falls
    SFX_SwingHeavy_   the same, lower and longer, for a two-handed one
    SFX_Shot_         a string let go: a click, a short low knock and air that falls in pitch
    SFX_Cast_         a low rush of air with a rumble under it. Nothing like the electric zap that warns of an enemy
    SFX_Hit_          a blow that lands: a click, a thud that falls in pitch, and a knock loud enough for small speakers

NO TONE THAT COULD BE HEARD AS A BEEP: all of it is filtered noise, except the thud of the blow, which falls in pitch and is
gone within a tenth of a second. The game is to sound dark, heavy and real.

EVERYTHING IS CALCULATED HERE from fixed seeds. NOBODY HAS HEARD THEM: they were shaped by calculation, and the project
owner judges them by ear. Only the standard library is used.
"""
from __future__ import annotations

import argparse
import array
import math
import pathlib
import random
import sys
import wave

FOLDER = pathlib.Path(__file__).resolve().parents[1] / "game" / "SourceArt" / "Sounds"
RATE = 48000
#: The highest a sample goes, of 1.
PEAK = 0.89


def hiss(seconds: float, seed: int, pitch, width: float) -> list[float]:
    """Noise let through only near `pitch(t)`, t from 0 to 1. A small `width` is a whistle, a large one is plain air."""
    rng, low, band, out = random.Random(seed), 0.0, 0.0, []
    count = int(seconds * RATE)
    for i in range(count):
        # Chamberlin's state variable filter: stable for these pitches at this rate.
        f = 2.0 * math.sin(math.pi * pitch(i / count) / RATE)
        low += f * band
        high = rng.uniform(-1.0, 1.0) - low - width * band
        band += f * high
        out.append(band)
    return level(out)


def tone(seconds: float, pitch) -> list[float]:
    """A pure tone at `pitch(t)`."""
    phase, out, count = 0.0, [], int(seconds * RATE)
    for i in range(count):
        phase += 2.0 * math.pi * pitch(i / count) / RATE
        out.append(math.sin(phase))
    return out


def level(samples: list[float], to: float = 1.0) -> list[float]:
    most = max(abs(s) for s in samples)
    return [s * to / most for s in samples]


def shaped(samples: list[float], rise: float, fall: float) -> list[float]:
    """Up over `rise` seconds, then down so that `fall` seconds later about a third is left. Ends at nought."""
    out, count = [], len(samples)
    for i, s in enumerate(samples):
        t = i / RATE
        loud = math.sin(0.5 * math.pi * t / rise) if t < rise else math.exp(-(t - rise) / fall)
        out.append(s * loud * min(1.0, (count - 1 - i) / (0.01 * RATE)))
    return out


def mixed(*parts: tuple[float, list[float]]) -> list[float]:
    out = [0.0] * max(len(p) for _, p in parts)
    for loud, part in parts:
        for i, s in enumerate(part):
            out[i] += loud * s
    return level(out, PEAK)


def swing(seed: int, seconds: float, low: float, high: float, rise: float, fall: float) -> list[float]:
    def arc(t: float) -> float:
        return low + (high - low) * math.sin(math.pi * min(1.0, t * 1.6) ** 0.8) ** 2
    return mixed((1.0, shaped(hiss(seconds, seed, arc, 0.5), rise, fall)),
                 (0.35, shaped(hiss(seconds, seed + 50, lambda t: 2.2 * arc(t), 0.9), rise, fall * 0.6)))


def shot(seed: int, low: float) -> list[float]:
    return mixed((0.6, shaped(hiss(0.04, seed, lambda t: 2600.0, 0.9), 0.001, 0.006)),
                 (1.0, shaped(hiss(0.16, seed + 50, lambda t: low * (1.0 - 0.3 * t), 0.7), 0.003, 0.03)),
                 (0.7, shaped(hiss(0.2, seed + 90, lambda t: 2200.0 - 1600.0 * t, 0.6), 0.004, 0.05)))


def cast(seed: int, low: float) -> list[float]:
    return mixed((1.0, shaped(hiss(0.36, seed, lambda t: low * (1.0 + 1.2 * t), 0.8), 0.02, 0.10)),
                 (0.7, shaped(hiss(0.36, seed + 50, lambda t: 0.3 * low, 0.8), 0.015, 0.09)),
                 (0.25, shaped(hiss(0.36, seed + 90, lambda t: 5.0 * low, 1.0), 0.03, 0.06)))


def hit(seed: int, low: float) -> list[float]:
    return mixed((0.55, shaped(hiss(0.03, seed, lambda t: 2800.0, 1.0), 0.0008, 0.005)),
                 (0.5, shaped(tone(0.22, lambda t: low * (0.4 + 0.6 * math.exp(-9.0 * t))), 0.002, 0.045)),
                 (1.0, shaped(hiss(0.14, seed + 50, lambda t: 900.0 - 350.0 * t, 0.7), 0.002, 0.035)))


SOUNDS = {
    "SFX_SwingLight_01": lambda: swing(11, 0.22, 700.0, 2300.0, 0.035, 0.05),
    "SFX_SwingLight_02": lambda: swing(12, 0.20, 800.0, 2700.0, 0.030, 0.045),
    "SFX_SwingLight_03": lambda: swing(13, 0.24, 620.0, 2000.0, 0.040, 0.05),
    "SFX_SwingLight_04": lambda: swing(14, 0.21, 740.0, 2450.0, 0.032, 0.048),
    "SFX_SwingHeavy_01": lambda: swing(21, 0.40, 260.0, 950.0, 0.070, 0.09),
    "SFX_SwingHeavy_02": lambda: swing(22, 0.38, 300.0, 1100.0, 0.065, 0.085),
    "SFX_SwingHeavy_03": lambda: swing(23, 0.44, 230.0, 820.0, 0.080, 0.10),
    "SFX_SwingHeavy_04": lambda: swing(24, 0.42, 280.0, 1000.0, 0.072, 0.09),
    "SFX_Shot_01": lambda: shot(31, 420.0),
    "SFX_Shot_02": lambda: shot(32, 480.0),
    "SFX_Shot_03": lambda: shot(33, 370.0),
    "SFX_Shot_04": lambda: shot(34, 450.0),
    "SFX_Cast_01": lambda: cast(41, 420.0),
    "SFX_Cast_02": lambda: cast(42, 480.0),
    "SFX_Cast_03": lambda: cast(43, 370.0),
    "SFX_Cast_04": lambda: cast(44, 450.0),
    "SFX_Hit_01": lambda: hit(51, 165.0),
    "SFX_Hit_02": lambda: hit(52, 185.0),
    "SFX_Hit_03": lambda: hit(53, 148.0),
    "SFX_Hit_04": lambda: hit(54, 200.0),
}


def recording(name: str) -> array.array:
    return array.array("h", (round(s * 32767.0) for s in SOUNDS[name]()))


def read(path: pathlib.Path) -> array.array:
    with wave.open(str(path), "rb") as held:
        if (held.getnchannels(), held.getsampwidth(), held.getframerate()) != (1, 2, RATE):
            raise ValueError(f"{path.name} is not one channel of 16 bits at {RATE} a second")
        samples = array.array("h", held.readframes(held.getnframes()))
    if sys.byteorder == "big":
        samples.byteswap()
    return samples


def write(path: pathlib.Path, samples: array.array) -> None:
    held = array.array("h", samples)
    if sys.byteorder == "big":
        held.byteswap()
    with wave.open(str(path), "wb") as out:
        out.setnchannels(1)
        out.setsampwidth(2)
        out.setframerate(RATE)
        out.writeframes(held.tobytes())


def same(one: array.array, other: array.array) -> bool:
    """Within two steps of 65,536: a sine is not rounded the same way on every machine."""
    return len(one) == len(other) and all(abs(a - b) <= 2 for a, b in zip(one, other, strict=True))


def loudest(samples: array.array, window: float) -> tuple[float, float]:
    """The loudest `window` seconds: how many decibels below full scale, and at which second it ends."""
    size = min(len(samples), int(window * RATE))
    total = sum(s * s for s in samples[:size])
    most, end = total, size
    for i in range(size, len(samples)):
        total += samples[i] ** 2 - samples[i - size] ** 2
        if total > most:
            most, end = total, i + 1
    return 10.0 * math.log10(most / size / 32768.0 ** 2), end / RATE


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--check", action="store_true", help="write nothing; fail if a file is not what this makes")
    parser.add_argument("--measure", action="store_true", help="write nothing; print each file's figures")
    chosen = parser.parse_args()
    wrong = []
    for name in SOUNDS:
        path = FOLDER / f"{name}.wav"
        if chosen.measure:
            held = read(path)
            print(f"{name}: {len(held) / RATE:.2f} s, loudest tenth {loudest(held, 0.1)[0]:.1f} dB, "
                  f"loudest 5 ms ends at {loudest(held, 0.005)[1]:.3f} s")
        elif chosen.check:
            if not path.is_file() or not same(read(path), recording(name)):
                wrong.append(path.name)
        else:
            FOLDER.mkdir(parents=True, exist_ok=True)
            write(path, recording(name))
            print(f"wrote {path.name}")
    if wrong:
        print("Not what tools/generate_sounds.py makes: " + ", ".join(wrong))
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
