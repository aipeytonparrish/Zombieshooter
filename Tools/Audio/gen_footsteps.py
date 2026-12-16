"""Synthesizes the footstep set (our own audio, no recordings), used by the survivor and by the infected:

  fs_concrete_1..4   - a boot on pavement: a short click, a dry scuff, a little weight underneath
  fs_metal_1..4      - a boot on a grate / container roof / fire escape: the thump plus a brief metallic ring
  fs_dirt_1..4       - gravel and rubble: a crunch of grains over a soft thump
  fs_wood_1..3       - planks and pallets: a hollow knock
  fs_land_1..2       - landing from a jump or a drop: both boots, a deep thump and the gear slapping
  fs_slide           - a slide: a long gravelly scrape that dies off
  zfs_shuffle_1..4   - a shambler's bare foot dragging, then setting down
  zfs_run_1..4       - a runner's wet slapping footfall (louder, sharper)

Pure standard library. Usage: python -I gen_footsteps.py <outDir>
"""
import array
import math
import os
import random
import sys
import wave

RATE = 32000
TAU = 2.0 * math.pi


def write(path, samples, level=0.9):
    peak = max(1e-6, max(abs(s) for s in samples))
    data = array.array("h", [max(-32767, min(32767, int(level * s / peak * 32767))) for s in samples])
    with wave.open(path, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(RATE)
        w.writeframes(data.tobytes())


class OnePole:
    def __init__(self, cutoff_hz):
        self.set(cutoff_hz)
        self.y = 0.0

    def set(self, cutoff_hz):
        self.a = 1.0 - math.exp(-TAU * max(10.0, cutoff_hz) / RATE)

    def __call__(self, x):
        self.y += self.a * (x - self.y)
        return self.y


def lowpass(samples, cutoff, passes=2):
    for _ in range(passes):
        f = OnePole(cutoff)
        samples = [f(s) for s in samples]
    return samples


def highpass(samples, cutoff, passes=1):
    for _ in range(passes):
        f = OnePole(cutoff)
        samples = [s - f(s) for s in samples]
    return samples


def bandpass(samples, lo, hi):
    return lowpass(highpass(samples, lo), hi, 1)


def silence(seconds):
    return [0.0] * int(seconds * RATE)


def noise(seconds):
    return [random.uniform(-1.0, 1.0) for _ in range(int(seconds * RATE))]


def env_exp(n, decay_s, attack_s=0.0):
    a = max(1, int(attack_s * RATE))
    out = []
    for i in range(n):
        at = min(1.0, i / a) if a > 1 else 1.0
        out.append(at * math.exp(-i / (decay_s * RATE)))
    return out


def mul(samples, env):
    return [s * e for s, e in zip(samples, env)]


def mix(*parts):
    n = max(len(p) for p in parts)
    out = [0.0] * n
    for p in parts:
        for i, s in enumerate(p):
            out[i] += s
    return out


def delay(samples, seconds):
    return silence(seconds) + samples


def gain(samples, g):
    return [s * g for s in samples]


def thump(freq, decay_s, seconds=None, pitch_drop=0.6):
    """A pitched low knock: a sine that falls in pitch as it dies (weight on the ground)."""
    seconds = seconds or decay_s * 5.0
    n = int(seconds * RATE)
    out = []
    phase = 0.0
    for i in range(n):
        t = i / RATE
        f = freq * (pitch_drop + (1.0 - pitch_drop) * math.exp(-t / (decay_s * 0.5)))
        phase += TAU * f / RATE
        out.append(math.sin(phase) * math.exp(-t / decay_s))
    return out


def ring(partials, decay_s, seconds=None):
    """Decaying inharmonic partials (metal)."""
    seconds = seconds or decay_s * 4.0
    n = int(seconds * RATE)
    out = [0.0] * n
    for freq, amp, dec in partials:
        for i in range(n):
            t = i / RATE
            out[i] += amp * math.sin(TAU * freq * t) * math.exp(-t / (decay_s * dec))
    return out


def click(seconds, lo, hi, decay_s, attack_s=0.0015):
    return mul(bandpass(noise(seconds), lo, hi), env_exp(int(seconds * RATE), decay_s, attack_s))


def grains(seconds, count, lo, hi, grain_s=0.006, spread=1.0):
    """Many tiny clicks over the duration, denser at the start (gravel settling under a boot)."""
    n = int(seconds * RATE)
    out = [0.0] * n
    for _ in range(count):
        # Skewed toward the start of the window.
        at = int((random.random() ** 1.6) * spread * (n - 1))
        g = click(grain_s, lo, hi, grain_s * 0.4)
        amp = random.uniform(0.3, 1.0)
        for i, s in enumerate(g):
            if at + i < n:
                out[at + i] += s * amp
    return out


# ---- surfaces ---------------------------------------------------------------------------------

def concrete():
    scuff = gain(click(0.11, 300, 2600, 0.03), 0.9)
    heel = gain(click(0.02, 900, 5000, 0.004), 0.5)
    body = gain(thump(random.uniform(75, 95), 0.025), 0.55)
    tail = gain(delay(mul(lowpass(noise(0.09), 1400), env_exp(int(0.09 * RATE), 0.03)), 0.015), 0.25)
    return mix(heel, scuff, body, tail)


def metal():
    body = gain(thump(random.uniform(65, 85), 0.03), 0.7)
    hit = gain(click(0.025, 600, 4500, 0.006), 0.6)
    base = random.uniform(380, 620)
    partials = [(base, 0.5, 1.0), (base * 2.37, 0.3, 0.7), (base * 3.9, 0.22, 0.5), (base * 5.6, 0.12, 0.35)]
    metallic = gain(ring(partials, random.uniform(0.09, 0.14)), 0.45)
    rattle = gain(delay(grains(0.08, 6, 1500, 5000, 0.004), 0.02), 0.25)
    return mix(body, hit, metallic, rattle)


def dirt():
    body = gain(thump(random.uniform(60, 80), 0.03), 0.45)
    crunch = gain(grains(0.14, random.randint(22, 34), 500, 3200, 0.007), 0.9)
    bed = gain(mul(lowpass(noise(0.12), 1800), env_exp(int(0.12 * RATE), 0.035, 0.004)), 0.4)
    return mix(body, crunch, bed)


def wood():
    knock = gain(thump(random.uniform(140, 190), 0.03, pitch_drop=0.8), 0.8)
    hollow = gain(mul(bandpass(noise(0.07), 180, 700), env_exp(int(0.07 * RATE), 0.03, 0.002)), 0.5)
    tap = gain(click(0.015, 1200, 5000, 0.004), 0.35)
    return mix(knock, hollow, tap)


def land():
    boot1 = gain(mix(click(0.05, 300, 2800, 0.015), thump(70, 0.05)), 0.9)
    boot2 = delay(gain(mix(click(0.05, 300, 2800, 0.015), thump(62, 0.06)), 0.8), random.uniform(0.03, 0.05))
    deep = gain(thump(48, 0.11, pitch_drop=0.5), 0.9)
    gear = gain(delay(grains(0.14, 7, 1200, 5000, 0.005), 0.04), 0.3)
    scuff = gain(delay(mul(lowpass(noise(0.18), 1200), env_exp(int(0.18 * RATE), 0.06)), 0.02), 0.3)
    return mix(boot1, boot2, deep, gear, scuff)


def slide():
    n = int(0.95 * RATE)
    raw = noise(0.95)
    # The scrape darkens and dies as the slide loses speed.
    f = OnePole(3000.0)
    out = []
    for i, s in enumerate(raw):
        t = i / n
        f.set(3000.0 - 2200.0 * t)
        amp = (1.0 - t) ** 1.3 * (0.75 + 0.25 * math.sin(TAU * 11.0 * t))
        out.append(f(s) * amp)
    out = highpass(out, 150)
    grit = gain(grains(0.95, 60, 600, 3500, 0.006, spread=1.0), 0.5)
    grit = [g * (1.0 - i / len(grit)) for i, g in enumerate(grit)]
    start = gain(click(0.04, 300, 2500, 0.012), 0.6)
    return mix(out, grit, start)


def zombie_shuffle():
    # A foot dragged over the pavement, then set down: a soft drag swelling then dropping, a dull bare-foot thud.
    n = int(0.22 * RATE)
    drag = lowpass(noise(0.22), 900)
    env = [math.sin(math.pi * min(1.0, i / n)) ** 1.5 for i in range(n)]
    drag = gain(mul(drag, env), 0.7)
    thud = gain(delay(thump(random.uniform(70, 90), 0.03), 0.17), 0.5)
    pat = gain(delay(click(0.03, 200, 1500, 0.008), 0.17), 0.4)
    return mix(drag, thud, pat)


def zombie_run():
    # A wet bare foot slapping down hard.
    slap = gain(click(0.035, 400, 3000, 0.009, 0.001), 1.0)
    splat = gain(mul(bandpass(noise(0.06), 700, 2600), env_exp(int(0.06 * RATE), 0.02, 0.003)), 0.55)
    thud = gain(thump(random.uniform(80, 105), 0.028), 0.75)
    return mix(slap, splat, thud)


def main():
    out = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(__file__), "..", "..", "SourceArt", "Generated", "Footsteps")
    os.makedirs(out, exist_ok=True)
    random.seed(2612)
    made = []

    def emit(name, samples, level=0.85):
        p = os.path.join(out, name + ".wav")
        write(p, samples, level)
        made.append(name)

    for i in range(1, 5):
        emit("fs_concrete_%d" % i, concrete(), 0.8)
        emit("fs_metal_%d" % i, metal(), 0.85)
        emit("fs_dirt_%d" % i, dirt(), 0.8)
        emit("zfs_shuffle_%d" % i, zombie_shuffle(), 0.75)
        emit("zfs_run_%d" % i, zombie_run(), 0.9)
    for i in range(1, 4):
        emit("fs_wood_%d" % i, wood(), 0.8)
    for i in range(1, 3):
        emit("fs_land_%d" % i, land(), 0.95)
    emit("fs_slide", slide(), 0.85)
    print("wrote %d footstep sounds to %s" % (len(made), out))


if __name__ == "__main__":
    main()
