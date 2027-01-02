"""Sprawdza styk sześciu kół z bryłami gruntu w Colony02.bin na trasie Khepri.

Każdy wiersz wejścia zawiera X Y Z środka koła w cm i kąt yaw w stopniach,
oddzielone spacjami. Kolejno sześć kół na stację od 47 do 107 m co 1 mm.
Test mierzy pionowy odstęp na środkowym obwodzie opony. Nie sprawdza boków
opon, ozdobnych powierzchni bez kolizji ani symulacji fizyki Unreal Engine.
"""
import argparse
import math
from pathlib import Path
import struct
import sys
import zlib


MAP_FILE = Path(__file__).resolve().parents[1] / "Content/FrontierData/Colony02.bin"
HEADER = struct.Struct("<4sii")
HULL = struct.Struct("<8fi")
WHEELS = 6
STATIONS = 60001
RADIUS_CM = 36.5
TOLERANCE_CM = 0.001


def ground_boxes(path):
    """Read the collision prefix, independent of navigation and visual geometry."""
    raw = path.read_bytes()
    magic, level, size = HEADER.unpack_from(raw)
    if magic != b"FCO5" or level != 2 or not 1024 <= size <= 48 * 1024 * 1024:
        raise ValueError(f"{path}: invalid Khepri map header")
    decoder = zlib.decompressobj()
    data = decoder.decompress(raw[HEADER.size:], size + 1)
    if not decoder.eof or decoder.unused_data or len(data) != size:
        raise ValueError(f"{path}: incomplete or inconsistent FCO5 payload")
    count, = struct.unpack_from("<i", data)
    if not 20 <= count <= 4096 or 4 + count * HULL.size > size:
        raise ValueError(f"{path}: invalid collision prefix")
    for i in range(count):
        *box, ground = HULL.unpack_from(data, 4 + i * HULL.size)
        if (ground not in (0, 1) or not all(math.isfinite(x) for x in box)
                or not all(0 < scale <= 700 for scale in box[3:6])):
            raise ValueError(f"{path}: invalid collision box {i}")
        if ground:
            yield box


def upper_faces(x, y, z, length, width, height, yaw, pitch):
    """Project every upward face of the scaled UE cube, including inclined ends."""
    yaw, pitch = math.radians(yaw), math.radians(pitch)
    cy, sy = math.cos(yaw), math.sin(yaw)
    cp, sp = math.cos(pitch), math.sin(pitch)
    axes = ((cp * cy, cp * sy, sp), (-sy, cy, 0.), (-sp * cy, -sp * sy, cp))
    half = (length * 50., width * 50., height * 50.)
    for i, (nx, ny, nz) in enumerate(axes):
        if abs(nz) < 1.e-12:
            continue
        offset = math.copysign(half[i], nz)
        x0, y0, z0 = x + offset * nx, y + offset * ny, z + offset * nz
        # The plane height is z0 + gx * (x - x0) + gy * (y - y0).
        gx, gy = -nx / nz, -ny / nz
        extent_x = 0.
        bounds = []
        for j, (tx, ty, tz) in enumerate(axes):
            if i != j:
                extent_x += half[j] * abs(tx)
                bounds.append((tx + tz * gx, ty + tz * gy, half[j]))
        yield (x0 - extent_x, x0 + extent_x), (x0, y0, z0, gx, gy, bounds)


def ground_index(path):
    # One-metre bins keep the dense check local without assuming a fixed road.
    bins = {}
    for box in ground_boxes(path):
        for (start, end), face in upper_faces(*box):
            for station in range(math.floor(start / 100), math.floor(end / 100) + 1):
                bins.setdefault(station, []).append(face)
    if not bins:
        raise ValueError(f"{path}: missing ground boxes")
    return bins


def contact_height(bins, x, y, yaw):
    """Minimum wheel centre Z for nonpenetration against all overlapping faces."""
    angle = math.radians(yaw)
    c, s = math.cos(angle), math.sin(angle)
    radius = RADIUS_CM
    extent = radius * abs(c)
    best = -math.inf
    for station in range(math.floor((x - extent) / 100), math.floor((x + extent) / 100) + 1):
        for x0, y0, z0, gx, gy, bounds in bins.get(station, ()):
            dx, dy = x - x0, y - y0
            # Clip the horizontal diameter u along (c, s) to this face.
            lo, hi = -radius, radius
            for ax, ay, half in bounds:
                base = ax * dx + ay * dy
                rate = ax * c + ay * s
                if abs(rate) < 1.e-12:
                    if abs(base) > half + 1.e-10:
                        break
                else:
                    left, right = (-half - base) / rate, (half - base) / rate
                    if rate < 0:
                        left, right = right, left
                    lo, hi = max(lo, left), min(hi, right)
                    if hi < lo - 1.e-11:
                        break
            else:
                # Maximise slope*u + sqrt(r^2-u^2) at a tangent or a face edge.
                slope = gx * c + gy * s
                u = min(hi, max(lo, radius * slope / math.hypot(1., slope)))
                arc = math.sqrt(max(0., radius * radius - u * u))
                best = max(best, z0 + gx * dx + gy * dy + slope * u + arc)
    return best


def check(samples, bins):
    count = failures = 0
    worst = None
    with samples.open(encoding="utf-8-sig") as stream:
        for count, line in enumerate(stream, 1):
            station, wheel = divmod(count - 1, WHEELS)
            if station >= STATIONS:
                raise ValueError(f"{samples}: extra row {count}")
            try:
                x, y, z, yaw = map(float, line.split())
            except ValueError as exc:
                raise ValueError(f"{samples}:{count}: expected X Y Z Yaw") from exc
            if not all(map(math.isfinite, (x, y, z, yaw))):
                raise ValueError(f"{samples}:{count}: non-finite value")
            depth = 47. + station * 0.001
            if abs(x - depth * 100.) > 200.:
                raise ValueError(f"{samples}:{count}: hub outside the expected station")
            expected = contact_height(bins, x, y, yaw)
            if not math.isfinite(expected):
                raise ValueError(f"{samples}:{count}: no ground under wheel")
            gap = z - expected
            if abs(gap) > TOLERANCE_CM:
                failures += 1
            if worst is None or abs(gap) > abs(worst[0]):
                worst = (gap, count, depth, wheel + 1, x, y, z, yaw, expected)
    if count != WHEELS * STATIONS:
        raise ValueError(f"{samples}: expected {WHEELS * STATIONS} rows, got {count}")
    gap, row, depth, wheel, x, y, z, yaw, expected = worst
    print(f"Tolerance: +/-{TOLERANCE_CM:.6f} cm (positive gap = air, negative = penetration)")
    print(f"Worst sample: row {row}, depth {depth:.3f} m, wheel {wheel}/6, gap {gap:+.9f} cm")
    print(f"Hub ({x:.7f}, {y:.7f}, {z:.7f}) cm, yaw {yaw:.7f} deg, expected Z {expected:.9f} cm")
    print(f"{'FAIL' if failures else 'PASS'}: {count} wheel samples, {STATIONS} stations, "
          f"{failures} outside tolerance")
    return 1 if failures else 0


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("samples", type=Path, help="Freighter hub samples, e.g. Saved/dense.csv")
    parser.add_argument("--map", type=Path, default=MAP_FILE, help="Path to Colony02.bin")
    args = parser.parse_args()
    try:
        return check(args.samples, ground_index(args.map))
    except (OSError, ValueError, struct.error, zlib.error) as exc:
        print(f"ERROR: {exc}", file=sys.stderr)
        return 2


if __name__ == "__main__":
    sys.exit(main())
