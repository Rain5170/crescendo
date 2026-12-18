#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""convert_calibration.py

Convert third-party EQ exports (AutoEq ParametricEQ.txt / GraphicEQ.txt,
Equalizer APO / Peace config, and generic freq,gain CSV) into a native
Crescendo ``.ceq`` headphone calibration file as defined in
``docs/CALIBRATION_FORMAT.md``.

GraphicEQ / CSV curves are fitted to at most 10 PEQ biquad bands
(greedy peak-picking + Levenberg-Marquardt least-squares refinement) and
report max/RMS fitting error (in dB) to both stdout and ``.ceq`` comments.

The script intentionally uses only the Python 3 standard library so that it
can be packaged into a small single-file executable with PyInstaller and run
on machines without numpy/pandas.

Usage:
    python convert_calibration.py INPUT [INPUT ...] [--output OUT] [--name NAME]
        [--format {auto,autoeq,equalizerapo,csv,peace,ceq}]
        [--mode {peq,graphic}] [--overflow {top,truncate,refit,error}] [--demo]

Exit codes:
    0  success
    1  conversion/parse error (a Chinese message is written to stderr)
    2  bad command line (missing input, etc.)
"""

import argparse
import json
import math
import os
import re
import sys


def _enable_utf8_console():
    """Make Chinese messages display correctly on a GBK Windows console."""
    try:
        import ctypes
        k32 = ctypes.windll.kernel32
        k32.SetConsoleOutputCP(65001)
        k32.SetConsoleCP(65001)
    except Exception:
        pass
    for stream in (sys.stdout, sys.stderr):
        try:
            stream.reconfigure(encoding='utf-8', errors='replace')
        except Exception:
            pass


def _is_own_console():
    """Return True when launched in a standalone Windows console (double-click / drag-drop)."""
    if sys.platform != 'win32':
        return False
    try:
        import ctypes
        buf = (ctypes.c_uint * 4)()
        count = ctypes.windll.kernel32.GetConsoleProcessList(buf, 4)
        return count == 1
    except Exception:
        return False


# ---------------------------------------------------------------------------
# Constants
# ---------------------------------------------------------------------------

# ISO 1/3-octave center frequencies (Hz), 31 bands from 20 Hz to 20 kHz.
ISO_31_CENTERS = [
    20.0, 25.0, 31.5, 40.0, 50.0, 63.0, 80.0, 100.0, 125.0,
    160.0, 200.0, 250.0, 315.0, 400.0, 500.0, 630.0, 800.0, 1000.0,
    1250.0, 1600.0, 2000.0, 2500.0, 3150.0, 4000.0, 5000.0, 6300.0,
    8000.0, 10000.0, 12500.0, 16000.0, 20000.0,
]

GAIN_MIN = -20.0
GAIN_MAX = 12.0
PEQ_GAIN_MIN = -12.0
PEQ_GAIN_MAX = 12.0
Q_MIN = 0.1
Q_MAX = 30.0
PEQ_Q_MIN = 0.1
PEQ_Q_MAX = 10.0
FREQ_MIN = 20.0
FREQ_MAX = 20000.0
DEFAULT_Q = 0.707
DEFAULT_SAMPLE_RATE = 44100
MAX_FILTERS = 10

# Canonical filter type mapping (accepts the aliases listed in the spec).
TYPE_ALIASES = {
    'PK': 'PK', 'PEAKING': 'PK', 'PEQ': 'PK',
    'LSC': 'LSC', 'LS': 'LSC', 'LOWSHELF': 'LSC',
    'HSC': 'HSC', 'HS': 'HSC', 'HIGHSHELF': 'HSC',
    'LP': 'LP', 'LOWPASS': 'LP',
    'HP': 'HP', 'HIGHPASS': 'HP',
    'NO': 'NO', 'NOTCH': 'NO',
    'BP': 'BP', 'BANDPASS': 'BP',
    'AP': 'AP', 'ALLPASS': 'AP',
}

# Filter types whose gain field is only a syntactic placeholder (written 0).
NO_GAIN_TYPES = frozenset({'LP', 'HP', 'NO', 'BP', 'AP'})

# Filter types supported by the RBJ PEQ fitter.
FITTABLE_TYPES = frozenset({'PK', 'LSC', 'HSC'})

# A signed floating-point number; deliberately has no capturing groups so
# that re.findall returns the full matched substrings.
_NUM = r'[+-]?(?:\d+(?:\.\d*)?|\.\d+)(?:[eE][+-]?\d+)?'
_NUM_RE = re.compile(_NUM)


class ParseError(Exception):
    """Raised when an input file cannot be parsed into a calibration."""


def warn(message):
    """Write a non-fatal warning to stderr."""
    print('警告: %s' % message, file=sys.stderr)


# ---------------------------------------------------------------------------
# Small numeric / formatting helpers
# ---------------------------------------------------------------------------

def parse_number(token):
    """Return the float in *token*, stripping optional Hz/dB/db suffixes."""
    cleaned = token.strip()
    if not cleaned:
        raise ParseError('缺少数值字段')
    cleaned_no_unit = re.sub(r'(?:hz|db)\s*$', '', cleaned, flags=re.IGNORECASE).strip()
    m = re.fullmatch(_NUM, cleaned_no_unit)
    if m is None:
        raise ParseError('无法解析数值: %r' % (token,))
    val = float(m.group(0))
    if not math.isfinite(val):
        raise ParseError('数值非法 (NaN/Inf): %r' % (token,))
    return val


def clamp(value, low, high):
    """Clamp *value* into [low, high]; return (clamped_value, changed)."""
    if value < low:
        return low, True
    if value > high:
        return high, True
    return value, False


def fmt_freq(value):
    """Format a frequency without a spurious trailing '.0'."""
    value = round(float(value), 4)
    if value == int(value):
        return str(int(value))
    return format(value, 'g')


def fmt_gain(value):
    """Format a gain in dB with one decimal place."""
    if abs(value) < 0.05:
        value = 0.0
    return '%.1f' % value


def fmt_q(value):
    """Format a Q / shelf-slope value with two decimal places."""
    return '%.2f' % value


def split_key_value(line):
    """Split ``key[:=]value`` on the first ':' or '=' (if any).

    Returns ``(key, value)`` with both stripped; when no delimiter is present
    the whole line is returned as the key and the value is empty.
    """
    m = re.match(r'^\s*([^:=]+?)\s*[:=]\s*(.*)$', line)
    if m:
        return m.group(1).strip(), m.group(2).strip()
    return line.strip(), ''


def extract_field(text, *keywords):
    """Extract a numeric value following one of *keywords* (Fc, Gain, Q...).

    Handles ``Fc 105``, ``Fc=105`` and ``Fc: 105`` styles, case-insensitively.
    """
    for kw in keywords:
        pat = re.compile(r'\b' + re.escape(kw) + r'\b\s*[:=]?\s*(' + _NUM + r')',
                         re.IGNORECASE)
        m = pat.search(text)
        if m:
            val = float(m.group(1))
            if not math.isfinite(val):
                raise ParseError('字段 %s 数值非法: %s' % (kw, text))
            return val
    return None


# ---------------------------------------------------------------------------
# Internal representation
# ---------------------------------------------------------------------------

class Calibration:
    """Normalised calibration (mirrors the spec's HeadphoneCalibration)."""

    def __init__(self):
        self.name = None
        self.device = None
        self.preamp = None            # None means "not specified"
        self.sample_rate = DEFAULT_SAMPLE_RATE
        self.filters = []             # list of (type, freq, gain, q)
        self.graphic_points = []      # list of (freq, gain)
        self.notes = []               # extra comment lines to write into .ceq
        self.fit_stats = None         # (n_points, n_bands, max_err, rms_err)


# ---------------------------------------------------------------------------
# Parsers
# ---------------------------------------------------------------------------

def parse_line_based(text, source_name):
    """Parse AutoEq / Equalizer APO / native-ceq style text into Calibration."""
    cal = Calibration()
    text = text.lstrip('\ufeff')
    for raw in text.splitlines():
        line = raw.strip()
        if not line or line.startswith('#'):
            continue
        key, value = split_key_value(line)
        kl = key.lower()
        if kl.startswith('filter'):
            parsed = parse_filter(key, value)
            if parsed is not None:
                cal.filters.append(parsed)
        elif kl == 'graphiceq':
            cal.graphic_points.extend(parse_graphiceq(value))
        elif kl == 'graphic':
            cal.graphic_points.append(parse_graphic_point(value))
        elif kl == 'preamp':
            if not value:
                raise ParseError('Preamp 行缺少数值: %s' % line)
            cal.preamp = parse_number(value)
        elif kl == 'name':
            cal.name = value if value else None
        elif kl == 'device':
            cal.device = value if value else None
        elif kl in ('sample_rate', 'samplerate'):
            if not value:
                raise ParseError('sample_rate 行缺少数值: %s' % line)
            sr = int(round(parse_number(value)))
            if sr <= 0:
                raise ParseError('sample_rate 必须为正整数: %s' % line)
            cal.sample_rate = sr
        else:
            warn('忽略无法识别的行: %s' % line)
    return cal


def parse_filter(key, value):
    """Parse one ``Filter``/``filter`` line into (type, freq, gain, q), or None if OFF."""
    if not value.strip():
        raise ParseError('滤波器行缺少内容: %s' % key)
    # Equalizer APO / AutoEq style uses ON/OFF or Fc/Gain/Q keywords.
    if (re.match(r'^\s*(?:ON|OFF)\b', value, re.IGNORECASE)
            or re.search(r'\b(?:Fc|Freq|Gain)\b', value, re.IGNORECASE)):
        return parse_apo_filter(value)
    return parse_ceq_filter(value)


def parse_apo_filter(value):
    """Parse ``[ON|OFF] TYPE Fc <f> [Hz] Gain <g> [dB] Q <q>`` style."""
    m = re.match(r'^\s*(?:(?P<state>ON|OFF)\s+)?(?P<type>[A-Za-z]+)(?P<rest>.*)$',
                 value, re.IGNORECASE)
    if m is None:
        raise ParseError('无法解析参数滤波器行: %s' % value)
    if m.group('state') and m.group('state').upper() == 'OFF':
        warn('跳过已禁用的滤波器 (OFF): %s' % value.strip())
        return None
    ftype = canonical_type(m.group('type'))
    rest = m.group('rest')
    freq = extract_field(rest, 'Fc', 'Freq', 'F')
    gain = extract_field(rest, 'Gain', 'G')
    q = extract_field(rest, 'Q', 'S')
    if freq is None:
        raise ParseError('滤波器缺少频率 Fc: %s' % value)
    if ftype not in NO_GAIN_TYPES and gain is None:
        raise ParseError('滤波器 %s 缺少增益 Gain: %s' % (ftype, value))
    if gain is None:
        gain = 0.0
    if q is None:
        if ftype in ('LP', 'HP'):
            q = DEFAULT_Q
        else:
            raise ParseError('滤波器 %s 缺少 Q 值: %s' % (ftype, value))
    return (ftype, freq, gain, q)


def parse_ceq_filter(value):
    """Parse native-ceq style ``TYPE freq gain q``."""
    m = re.match(r'^\s*(?P<type>[A-Za-z]+)(?P<rest>.*)$', value)
    if m is None:
        raise ParseError('无法解析原生 filter 行: %s' % value)
    ftype = canonical_type(m.group('type'))
    raw_tokens = [t for t in re.split(r'[\s,;]+', m.group('rest').strip()) if t]
    # Merge standalone unit words ("100", "Hz" -> "100Hz") before numeric validation.
    tokens = []
    for tok in raw_tokens:
        if tok.lower() in ('hz', 'db') and tokens:
            tokens[-1] = tokens[-1] + tok
        else:
            tokens.append(tok)
    if len(tokens) < 3:
        raise ParseError('原生 filter 行需要 type freq gain q 四个字段: %s' % value)
    if len(tokens) > 3:
        raise ParseError('原生 filter 行字段过多: %s' % value)
    nums = [parse_number(tok) for tok in tokens]
    return (ftype, nums[0], nums[1], nums[2])


def canonical_type(token):
    """Map a filter-type token to its canonical form."""
    ct = TYPE_ALIASES.get(token.upper())
    if ct is None:
        raise ParseError('未知滤波器类型: %r' % token)
    return ct


def parse_graphiceq(value):
    """Parse ``GraphicEQ: 20 -1.0; 25 -1.2; ...`` into (freq, gain) pairs."""
    if not value.strip():
        raise ParseError('GraphicEQ 行没有数值')
    # Split by semicolon when present so malformed individual pairs are caught cleanly.
    if ';' in value:
        points = []
        for seg in value.split(';'):
            seg = seg.strip()
            if not seg:
                continue
            parts = [p for p in re.split(r'[\s,]+', seg) if p]
            if len(parts) != 2:
                raise ParseError('GraphicEQ 频率/增益必须成对出现: %s' % seg)
            points.append((parse_number(parts[0]), parse_number(parts[1])))
        if not points:
            raise ParseError('GraphicEQ 行没有数值')
        return points

    nums = [float(x) for x in _NUM_RE.findall(value)]
    if not nums:
        raise ParseError('GraphicEQ 行没有数值: %s' % value)
    if len(nums) % 2 != 0:
        raise ParseError('GraphicEQ 频率/增益必须成对出现: %s' % value)
    return [(nums[i], nums[i + 1]) for i in range(0, len(nums), 2)]


def parse_graphic_point(value):
    """Parse a native ``graphic: freq gain`` point."""
    raw_tokens = [t for t in re.split(r'[\s,;]+', value.strip()) if t]
    tokens = []
    for tok in raw_tokens:
        if tok.lower() in ('hz', 'db') and tokens:
            tokens[-1] = tokens[-1] + tok
        else:
            tokens.append(tok)
    if len(tokens) != 2:
        raise ParseError('graphic 行需要 freq gain 两个数值: %s' % value)
    return (parse_number(tokens[0]), parse_number(tokens[1]))


def parse_csv(text, source_name):
    """Parse a two-column freq,gain CSV (header optional, any delimiter)."""
    points = []
    seen_data = False
    for raw in text.lstrip('\ufeff').splitlines():
        line = raw.strip()
        if not line or line.startswith('#'):
            continue
        nums = [float(x) for x in _NUM_RE.findall(line)]
        if len(nums) >= 2:
            points.append((nums[0], nums[1]))
            seen_data = True
        elif seen_data:
            raise ParseError('CSV 数据行缺少频率或增益列: %s' % line)
    if not points:
        raise ParseError('CSV 中未找到任何 freq,gain 数据行（需要两列数字）')
    return points


def parse_peace_json(text, source_name):
    """Best-effort parse of a JSON ``.peace`` export (gain array + preamp).

    Accepts ``{"preamp": ..., "frequencies": [...], "gains": [...]}`` or a
    list of band objects.  When the frequencies are missing but the gain list
    has 31 entries it is assumed to be the ISO 31-band layout.
    """
    try:
        data = json.loads(text)
    except json.JSONDecodeError as exc:
        raise ParseError('Peace JSON 解析失败: %s' % exc)

    preamp = 0.0
    points = []

    def get_first(*names):
        if isinstance(data, dict):
            for n in names:
                for k, v in data.items():
                    if isinstance(k, str) and k.lower() == n:
                        return v
        return None

    if isinstance(data, dict):
        p = get_first('preamp', 'pre_amp', 'preamplification')
        if p is not None:
            preamp = float(p)
        gains = get_first('gains', 'gain', 'values')
        freqs = get_first('frequencies', 'freqs', 'freq', 'frequency')
        if isinstance(gains, (list, tuple)):
            gains = [float(g) for g in gains]
            if isinstance(freqs, (list, tuple)) and len(freqs) == len(gains):
                points = [(float(f), g) for f, g in zip(freqs, gains)]
            elif len(gains) == 31:
                points = [(ISO_31_CENTERS[i], g) for i, g in enumerate(gains)]
            else:
                raise ParseError(
                    'Peace JSON 增益数组长度为 %d 且未提供对应频率，无法映射到图示点'
                    % len(gains))
        else:
            bands = get_first('bands')
            if isinstance(bands, list):
                for b in bands:
                    if not isinstance(b, dict):
                        continue
                    f = b.get('frequency', b.get('freq'))
                    g = b.get('gain', b.get('gainDb', b.get('gain_db')))
                    if f is not None and g is not None:
                        points.append((float(f), float(g)))
    if not points:
        raise ParseError('Peace JSON 中未找到增益数组与频率信息')
    cal = Calibration()
    cal.preamp = preamp
    cal.graphic_points = points
    return cal


# ---------------------------------------------------------------------------
# Normalisation, interpolation & RBJ biquad PEQ fitting
# ---------------------------------------------------------------------------

def normalize_filters(filters):
    """Clamp filter values and zero the gain of no-gain filter types."""
    out = []
    for ftype, freq, gain, q in filters:
        cfreq, c1 = clamp(freq, FREQ_MIN, FREQ_MAX)
        cgain, c2 = clamp(gain, GAIN_MIN, GAIN_MAX)
        cq, c3 = clamp(q, Q_MIN, Q_MAX)
        if ftype in NO_GAIN_TYPES:
            cgain = 0.0
            c2 = False
        if c1 or c2 or c3:
            warn('滤波器 %s 数值越界，已钳制 (freq=%s gain=%s q=%s)'
                 % (ftype, fmt_freq(cfreq), fmt_gain(cgain), fmt_q(cq)))
        out.append((ftype, cfreq, cgain, cq))
    return out


def normalize_points(points):
    """Clamp graphic point frequencies and gains."""
    out = []
    for freq, gain in points:
        cfreq, c1 = clamp(freq, FREQ_MIN, FREQ_MAX)
        cgain, c2 = clamp(gain, GAIN_MIN, GAIN_MAX)
        if c1 or c2:
            warn('图示点越界，已钳制 (freq=%s gain=%s)'
                 % (fmt_freq(cfreq), fmt_gain(cgain)))
        out.append((cfreq, cgain))
    return out


def interp_log(xs, ys, x):
    """Linear interpolation with *xs* (log10 Hz) ascending; return y at x."""
    if x <= xs[0]:
        return ys[0]
    if x >= xs[-1]:
        return ys[-1]
    lo, hi = 0, len(xs) - 1
    while hi - lo > 1:
        mid = (lo + hi) // 2
        if xs[mid] <= x:
            lo = mid
        else:
            hi = mid
    x0, x1 = xs[lo], xs[hi]
    if x1 == x0:
        return ys[lo]
    return ys[lo] + (ys[hi] - ys[lo]) * (x - x0) / (x1 - x0)


def resample_log(points, centers, warn_extrap=True):
    """Resample *points* to *centers* in the log-frequency domain.

    Out-of-range centers use the nearest endpoint value (extrapolation).
    """
    if not points:
        return []
    pts = sorted(points, key=lambda p: p[0])
    # Collapse duplicate frequencies (keep the last gain).
    dedup = []
    for p in pts:
        if dedup and abs(p[0] - dedup[-1][0]) < 1e-9:
            dedup[-1] = p
        else:
            dedup.append(p)
    pts = dedup
    xs = [math.log10(p[0]) for p in pts]
    ys = [p[1] for p in pts]
    min_f, max_f = pts[0][0], pts[-1][0]
    if warn_extrap and (min_f > 25.0 or max_f < 19500.0):
        warn('图示曲线频率范围为 %.1f~%.1f Hz，未覆盖 20~20000 Hz，'
             '超出部分按最近端点外推' % (min_f, max_f))
    out = []
    for c in centers:
        if c < min_f:
            out.append((c, ys[0]))
        elif c > max_f:
            out.append((c, ys[-1]))
        else:
            out.append((c, interp_log(xs, ys, math.log10(c))))
    return out


def biquad_db(ftype, fc, gain, q, phi_arr, fs=DEFAULT_SAMPLE_RATE):
    """Return RBJ cookbook biquad magnitude response in dB at precomputed sin^2(w/2)."""
    if abs(gain) < 1e-9:
        return [0.0] * len(phi_arr)
    w0 = 2.0 * math.pi * fc / float(fs)
    cw = math.cos(w0)
    sw = math.sin(w0)
    a_amp = 10.0 ** (gain / 40.0)
    alpha = sw / (2.0 * q)

    if ftype == 'PK':
        b0, b1, b2 = 1.0 + alpha * a_amp, -2.0 * cw, 1.0 - alpha * a_amp
        a0, a1, a2 = 1.0 + alpha / a_amp, -2.0 * cw, 1.0 - alpha / a_amp
    elif ftype == 'LSC':
        tsa = 2.0 * math.sqrt(a_amp) * alpha
        b0 = a_amp * ((a_amp + 1.0) - (a_amp - 1.0) * cw + tsa)
        b1 = 2.0 * a_amp * ((a_amp - 1.0) - (a_amp + 1.0) * cw)
        b2 = a_amp * ((a_amp + 1.0) - (a_amp - 1.0) * cw - tsa)
        a0 = (a_amp + 1.0) + (a_amp - 1.0) * cw + tsa
        a1 = -2.0 * ((a_amp - 1.0) + (a_amp + 1.0) * cw)
        a2 = (a_amp + 1.0) + (a_amp - 1.0) * cw - tsa
    elif ftype == 'HSC':
        tsa = 2.0 * math.sqrt(a_amp) * alpha
        b0 = a_amp * ((a_amp + 1.0) + (a_amp - 1.0) * cw + tsa)
        b1 = -2.0 * a_amp * ((a_amp - 1.0) + (a_amp + 1.0) * cw)
        b2 = a_amp * ((a_amp + 1.0) + (a_amp - 1.0) * cw - tsa)
        a0 = (a_amp + 1.0) - (a_amp - 1.0) * cw + tsa
        a1 = 2.0 * ((a_amp - 1.0) - (a_amp + 1.0) * cw)
        a2 = (a_amp + 1.0) - (a_amp - 1.0) * cw - tsa
    else:
        return [0.0] * len(phi_arr)

    bn0 = (b0 + b1 + b2) ** 2
    bn1 = 4.0 * (b0 * b1 + b1 * b2 + 4.0 * b0 * b2)
    bn2 = 16.0 * b0 * b2
    an0 = (a0 + a1 + a2) ** 2
    an1 = 4.0 * (a0 * a1 + a1 * a2 + 4.0 * a0 * a2)
    an2 = 16.0 * a0 * a2

    out = []
    for phi in phi_arr:
        num = bn0 - bn1 * phi + bn2 * phi * phi
        den = an0 - an1 * phi + an2 * phi * phi
        if num < 1e-30:
            num = 1e-30
        if den < 1e-30:
            den = 1e-30
        out.append(10.0 * math.log10(num / den))
    return out


def _solve_linear(mat_a, vec_b):
    """Solve dense linear system A x = b using partial-pivoted Gaussian elimination."""
    n = len(vec_b)
    aug = [row[:] + [vec_b[i]] for i, row in enumerate(mat_a)]
    for col in range(n):
        piv = max(range(col, n), key=lambda r: abs(aug[r][col]))
        aug[col], aug[piv] = aug[piv], aug[col]
        diag = aug[col][col]
        if abs(diag) < 1e-12:
            continue
        inv_diag = 1.0 / diag
        for j in range(col, n + 1):
            aug[col][j] *= inv_diag
        for r in range(n):
            if r != col and abs(aug[r][col]) > 1e-15:
                factor = aug[r][col]
                for j in range(col, n + 1):
                    aug[r][j] -= factor * aug[col][j]
    return [aug[i][n] for i in range(n)]


def fit_peq_bands(freqs, target_gains, input_preamp=0.0,
                  sample_rate=DEFAULT_SAMPLE_RATE, max_bands=MAX_FILTERS):
    """Fit <= *max_bands* PEQ filters (PK/LSC/HSC) + preamp offset to *target_gains*.

    Uses greedy peak-picking with bandwidth-estimated Q and Levenberg-Marquardt
    least-squares refinement. Returns ``(preamp_out, bands, max_err, rms_err)``,
    where errors are evaluated after rounding to ``.ceq`` output precision.
    """
    n = len(freqs)
    fs = float(sample_rate or DEFAULT_SAMPLE_RATE)
    phi = [math.sin(math.pi * f / fs) ** 2 for f in freqs]
    log_f = [math.log(f) for f in freqs]

    dc_min = GAIN_MIN - input_preamp
    dc_max = GAIN_MAX - input_preamp

    def eval_all(dc, bands):
        resp = [dc] * n
        for ft, fc, g, q in bands:
            r = biquad_db(ft, fc, g, q, phi, fs)
            for i in range(n):
                resp[i] += r[i]
        return resp

    def lm_refine(dc, bands, iters=12):
        m = len(bands)
        if m == 0:
            return clamp(sum(target_gains) / n, dc_min, dc_max)[0], []
        p = [clamp(dc, dc_min, dc_max)[0]]
        types = []
        for ft, fc, g, q in bands:
            types.append(ft)
            p.extend([math.log(fc), g, math.log(q)])

        def unpack(pv):
            d = clamp(pv[0], dc_min, dc_max)[0]
            bs = []
            for k in range(m):
                lfc, g, lq = pv[1 + 3 * k: 4 + 3 * k]
                fc = clamp(math.exp(clamp(lfc, math.log(FREQ_MIN), math.log(FREQ_MAX))[0]),
                           FREQ_MIN, FREQ_MAX)[0]
                g = clamp(g, PEQ_GAIN_MIN, PEQ_GAIN_MAX)[0]
                q = clamp(math.exp(clamp(lq, math.log(PEQ_Q_MIN), math.log(PEQ_Q_MAX))[0]),
                          PEQ_Q_MIN, PEQ_Q_MAX)[0]
                bs.append((types[k], fc, g, q))
            return d, bs

        def residuals(pv):
            d, bs = unpack(pv)
            r = eval_all(d, bs)
            return [r[i] - target_gains[i] for i in range(n)]

        lam = 1e-2
        res = residuals(p)
        sse = sum(x * x for x in res)
        np = len(p)
        h = 1e-4

        for _ in range(iters):
            jac = [[0.0] * np for _ in range(n)]
            for j in range(np):
                pj = p[j]
                p[j] = pj + h
                r2 = residuals(p)
                p[j] = pj
                inv_h = 1.0 / h
                for i in range(n):
                    jac[i][j] = (r2[i] - res[i]) * inv_h

            jtj = [[0.0] * np for _ in range(np)]
            jtr = [0.0] * np
            for i in range(n):
                ji = jac[i]
                ri = res[i]
                for j in range(np):
                    jtr[j] += ji[j] * ri
                    jij = ji[j]
                    for k in range(j, np):
                        jtj[j][k] += jij * ji[k]
            for j in range(np):
                for k in range(j):
                    jtj[j][k] = jtj[k][j]

            accepted = False
            for _try in range(4):
                mat_a = [row[:] for row in jtj]
                for j in range(np):
                    mat_a[j][j] += lam * max(mat_a[j][j], 1.0)
                delta = _solve_linear(mat_a, [-x for x in jtr])
                p_new = [p[j] + delta[j] for j in range(np)]
                d_new, bs_new = unpack(p_new)
                p_clamped = [d_new]
                for _, fc, g, q in bs_new:
                    p_clamped.extend([math.log(fc), g, math.log(q)])
                res_new = residuals(p_clamped)
                sse_new = sum(x * x for x in res_new)
                if sse_new < sse:
                    p = p_clamped
                    res = res_new
                    sse = sse_new
                    lam = max(lam * 0.3, 1e-5)
                    accepted = True
                    break
                lam *= 5.0
            if not accepted:
                break

        return unpack(p)

    dc = clamp(sum(target_gains) / n, dc_min, dc_max)[0]
    bands = []
    for _step in range(max_bands):
        resp = eval_all(dc, bands)
        res = [target_gains[i] - resp[i] for i in range(n)]
        max_err = max(abs(x) for x in res)
        rms_err = math.sqrt(sum(x * x for x in res) / n)
        if max_err < 0.08 and rms_err < 0.03:
            break

        idx = max(range(n), key=lambda i: abs(res[i]))
        peak_val = res[idx]
        half = 0.5 * abs(peak_val)
        sgn = 1.0 if peak_val >= 0.0 else -1.0
        lo_i = idx
        while lo_i > 0 and res[lo_i - 1] * sgn >= half:
            lo_i -= 1
        hi_i = idx
        while hi_i < n - 1 and res[hi_i + 1] * sgn >= half:
            hi_i += 1
        bw_oct = max((log_f[hi_i] - log_f[lo_i]) / math.log(2.0), 0.2)
        q_est = clamp(math.sqrt(2.0 ** bw_oct) / (2.0 ** bw_oct - 1.0), 0.4, 8.0)[0]
        g_init = clamp(peak_val, PEQ_GAIN_MIN, PEQ_GAIN_MAX)[0]

        candidates = [
            ('PK', freqs[idx], g_init, q_est),
            ('PK', freqs[idx], g_init, 1.4),
            ('PK', freqs[idx], g_init, 3.0),
        ]
        if freqs[idx] < 160.0:
            candidates.append(('LSC', clamp(freqs[idx] * 1.5, 40.0, 200.0)[0], g_init, 0.7))
        if freqs[idx] > 4000.0:
            candidates.append(('HSC', clamp(freqs[idx] * 0.7, 3000.0, 12000.0)[0], g_init, 0.7))

        best_cand = None
        best_sse = 1e30
        for ft, fc, g, q in candidates:
            r_cand = biquad_db(ft, fc, g, q, phi, fs)
            sse_c = sum((res[i] - r_cand[i]) ** 2 for i in range(n))
            if sse_c < best_sse:
                best_sse = sse_c
                best_cand = (ft, fc, g, q)
        bands.append(best_cand)

        if len(bands) in (2, 4, 6, 8, max_bands):
            dc, bands = lm_refine(dc, bands, iters=8 if len(bands) < max_bands else 16)

    dc, bands = lm_refine(dc, bands, iters=15)
    bands = [(ft, fc, g, q) for ft, fc, g, q in bands if abs(g) >= 0.05]
    bands.sort(key=lambda b: b[1])

    # Evaluate fitting error using the exact formatted/quantized values written to .ceq.
    preamp_out = clamp(float(fmt_gain(input_preamp + dc)), GAIN_MIN, GAIN_MAX)[0]
    dc_quant = preamp_out - input_preamp
    q_bands = [
        (ft, float(fmt_freq(fc)), float(fmt_gain(g)), float(fmt_q(q)))
        for ft, fc, g, q in bands
    ]
    resp_q = eval_all(dc_quant, q_bands)
    errs = [abs(resp_q[i] - target_gains[i]) for i in range(n)]
    max_err = max(errs)
    rms_err = math.sqrt(sum(e * e for e in errs) / n)
    return preamp_out, q_bands, max_err, rms_err


def fit_graphic_to_peq(cal):
    """Fit *cal.graphic_points* into <= 10 PEQ filters and update *cal* in place."""
    pts = normalize_points(cal.graphic_points)
    grid_freqs = [FREQ_MIN * ((FREQ_MAX / FREQ_MIN) ** (i / 119.0)) for i in range(120)]
    rs = resample_log(pts, grid_freqs, warn_extrap=True)
    target_freqs = [p[0] for p in rs]
    target_gains = [p[1] for p in rs]

    input_preamp = 0.0 if cal.preamp is None else cal.preamp
    preamp_out, bands, max_err, rms_err = fit_peq_bands(
        target_freqs, target_gains,
        input_preamp=input_preamp,
        sample_rate=cal.sample_rate or DEFAULT_SAMPLE_RATE,
        max_bands=MAX_FILTERS,
    )
    cal.preamp = preamp_out
    cal.filters = bands
    cal.fit_stats = (len(cal.graphic_points), len(bands), max_err, rms_err)
    cal.notes.append(
        'Fitted %d PEQ bands from %d graphic points (max_err=%.2f dB, rms_err=%.2f dB)'
        % (len(bands), len(cal.graphic_points), max_err, rms_err)
    )


def apply_filter_overflow(cal, overflow='top'):
    """Enforce MAX_FILTERS (10) on *cal.filters* according to *overflow* strategy."""
    total = len(cal.filters)
    if total <= MAX_FILTERS:
        return cal.filters

    if overflow == 'error':
        raise ParseError('滤波器数量 (%d) 超过上限 %d 段' % (total, MAX_FILTERS))

    if overflow == 'refit':
        if all(f[0] in FITTABLE_TYPES for f in cal.filters):
            grid_freqs = [FREQ_MIN * ((FREQ_MAX / FREQ_MIN) ** (i / 119.0)) for i in range(120)]
            fs = float(cal.sample_rate or DEFAULT_SAMPLE_RATE)
            phi = [math.sin(math.pi * f / fs) ** 2 for f in grid_freqs]
            target_gains = [0.0] * len(grid_freqs)
            for ft, fc, g, q in cal.filters:
                r = biquad_db(ft, fc, g, q, phi, fs)
                for i in range(len(grid_freqs)):
                    target_gains[i] += r[i]
            input_preamp = 0.0 if cal.preamp is None else cal.preamp
            preamp_out, bands, max_err, rms_err = fit_peq_bands(
                grid_freqs, target_gains,
                input_preamp=input_preamp,
                sample_rate=cal.sample_rate or DEFAULT_SAMPLE_RATE,
                max_bands=MAX_FILTERS,
            )
            warn('滤波器数量 (%d) 超过上限 %d 段，已合并拟合为 %d 段 PEQ '
                 '(最大误差 %.2f dB, RMS %.2f dB)'
                 % (total, MAX_FILTERS, len(bands), max_err, rms_err))
            cal.preamp = preamp_out
            cal.fit_stats = (total, len(bands), max_err, rms_err)
            cal.notes.append(
                'Merged/refitted %d filters into %d PEQ bands (max_err=%.2f dB, rms_err=%.2f dB)'
                % (total, len(bands), max_err, rms_err)
            )
            return bands
        warn('含不可拟合滤波器类型 (LP/HP/NO/BP/AP)，回退为按 |gain| 截断保留前 10 段')
        overflow = 'top'

    if overflow == 'truncate':
        warn('滤波器数量 (%d) 超过上限 %d 段，已截断保留前 %d 个滤波器'
             % (total, MAX_FILTERS, MAX_FILTERS))
        cal.notes.append('Truncated from %d to %d filters (kept first %d)'
                         % (total, MAX_FILTERS, MAX_FILTERS))
        return cal.filters[:MAX_FILTERS]

    # Default 'top': keep top MAX_FILTERS by importance (NO_GAIN_TYPES first, then |gain|),
    # preserving original file order.
    ranked = sorted(
        range(total),
        key=lambda i: (1 if cal.filters[i][0] in NO_GAIN_TYPES else 0,
                       abs(cal.filters[i][2]), -i),
        reverse=True,
    )
    keep_idx = sorted(ranked[:MAX_FILTERS])
    warn('滤波器数量 (%d) 超过上限 %d 段，已按 |gain| 截断保留最重要的前 %d 个滤波器'
         % (total, MAX_FILTERS, MAX_FILTERS))
    cal.notes.append('Truncated from %d to %d filters (kept top %d by |gain|)'
                     % (total, MAX_FILTERS, MAX_FILTERS))
    return [cal.filters[i] for i in keep_idx]


def render_ceq(cal, mode='peq', overflow='top'):
    """Render *cal* into the native ``.ceq`` text format."""
    if not cal.filters and not cal.graphic_points:
        raise ParseError('没有可输出的滤波器或图示点')

    # Reset transient notes/fit_stats so repeated render calls stay idempotent.
    cal.notes = []
    cal.fit_stats = None

    if cal.filters:
        if cal.graphic_points:
            warn('文件中同时存在 filter 与 graphic 点，已优先输出 %d 个滤波器'
                 % len(cal.filters))
        filters = normalize_filters(cal.filters)
        cal.filters = filters
        filters = apply_filter_overflow(cal, overflow=overflow)
        cal.filters = filters
        output_mode = 'filters'
    elif mode == 'peq':
        fit_graphic_to_peq(cal)
        filters = cal.filters
        output_mode = 'filters'
    else:
        output_mode = 'graphic'

    lines = ['# Crescendo CEQ v1']
    if cal.name:
        lines.append('name: %s' % cal.name)
    if cal.device:
        lines.append('device: %s' % cal.device)

    preamp = 0.0 if cal.preamp is None else cal.preamp
    preamp, c_pre = clamp(preamp, GAIN_MIN, GAIN_MAX)
    if c_pre:
        warn('preamp 数值越界，已钳制为 %s dB' % fmt_gain(preamp))
    lines.append('preamp: %s' % fmt_gain(preamp))
    lines.append('sample_rate: %d' % (cal.sample_rate or DEFAULT_SAMPLE_RATE))
    for note in cal.notes:
        lines.append('# %s' % note)
    lines.append('')

    if output_mode == 'filters':
        for ftype, freq, gain, q in filters:
            lines.append('filter: %s %s %s %s'
                         % (ftype, fmt_freq(freq), fmt_gain(gain), fmt_q(q)))
    else:
        resampled = resample_log(normalize_points(cal.graphic_points),
                                 ISO_31_CENTERS)
        for freq, gain in resampled:
            lines.append('graphic: %s %s' % (fmt_freq(freq), fmt_gain(gain)))

    return '\n'.join(lines) + '\n'


# ---------------------------------------------------------------------------
# Format detection and loading
# ---------------------------------------------------------------------------

def detect_format(text, filename):
    """Return the format id for *text* (see --format)."""
    stripped = text.lstrip('\ufeff').lstrip()
    if filename.lower().endswith('.peace') and stripped[:1] in ('{', '['):
        return 'peace_json'
    if re.search(r'\bGraphicEQ\s*[:=]', text, re.IGNORECASE):
        return 'equalizerapo'
    if re.search(r'^\s*filter\s*\d+\s*[:=]', text, re.IGNORECASE | re.MULTILINE):
        return 'autoeq'
    if re.search(r'^\s*(?:filter|graphic|preamp|name|device|sample_rate|samplerate)\s*[:=]',
                 text, re.IGNORECASE | re.MULTILINE):
        return 'ceq'
    return 'csv'


def load(text, filename, fmt='auto'):
    """Detect/parse *text* and return a Calibration."""
    if fmt == 'csv':
        cal = Calibration()
        cal.graphic_points = parse_csv(text, filename)
        return cal
    if fmt in ('autoeq', 'equalizerapo', 'ceq'):
        cal = parse_line_based(text, filename)
        if not cal.filters and not cal.graphic_points:
            raise ParseError('指定格式 %s 但文件不含 Filter/GraphicEQ 校准内容' % fmt)
        return cal
    if fmt == 'peace':
        stripped = text.lstrip('\ufeff').lstrip()
        if stripped[:1] in ('{', '['):
            return parse_peace_json(text, filename)
        cal = parse_line_based(text, filename)
        if not cal.filters and not cal.graphic_points:
            raise ParseError('指定格式 peace 但文件不含校准内容')
        return cal
    # auto
    detected = detect_format(text, filename)
    if detected == 'peace_json':
        return parse_peace_json(text, filename)
    if detected == 'csv':
        cal = Calibration()
        cal.graphic_points = parse_csv(text, filename)
        return cal
    cal = parse_line_based(text, filename)
    if not cal.filters and not cal.graphic_points:
        raise ParseError('未能在文件中识别到校准内容（Preamp/Filter/GraphicEQ/CSV）')
    return cal


# ---------------------------------------------------------------------------
# File I/O
# ---------------------------------------------------------------------------

def read_file(path):
    with open(path, 'rb') as f:
        data = f.read()
    for enc in ('utf-8-sig', 'gbk', 'latin-1'):
        try:
            return data.decode(enc)
        except UnicodeDecodeError:
            continue
    return data.decode('utf-8', errors='replace')


def write_file(path, text):
    parent = os.path.dirname(os.path.abspath(path))
    if parent and not os.path.exists(parent):
        os.makedirs(parent, exist_ok=True)
    with open(path, 'w', encoding='utf-8', newline='\n') as f:
        f.write(text)


def default_output_path(inpath):
    base, _ = os.path.splitext(inpath)
    return base + '.ceq'


# ---------------------------------------------------------------------------
# Demo & single-file conversion
# ---------------------------------------------------------------------------

def build_demo_calibration():
    cal = Calibration()
    cal.name = 'Demo Headphone Calibration'
    cal.preamp = -4.0
    cal.sample_rate = 44100
    cal.filters = [
        ('LSC', 105.0, 3.0, 0.7),
        ('PK', 210.0, -2.0, 1.2),
        ('PK', 3000.0, 2.5, 2.0),
        ('HSC', 8000.0, -1.5, 0.7),
    ]
    return cal


def convert_one(inpath, outpath=None, name=None, fmt='auto', mode='peq', overflow='top'):
    """Convert a single input file to ``.ceq``; returns ``(cal, outpath)``."""
    text = read_file(inpath)
    cal = load(text, inpath, fmt)
    if name:
        cal.name = name
    elif cal.name is None:
        cal.name = os.path.splitext(os.path.basename(inpath))[0]
    out = outpath or default_output_path(inpath)
    rendered = render_ceq(cal, mode=mode, overflow=overflow)
    write_file(out, rendered)
    return cal, out


def print_conversion_summary(cal, out):
    if cal.fit_stats is not None:
        n_pts, n_bands, max_err, rms_err = cal.fit_stats
        print('转换完成: 由 %d 个输入点拟合为 %d 段 PEQ -> %s '
              '(最大误差: %.2f dB, RMS 误差: %.2f dB)'
              % (n_pts, n_bands, out, max_err, rms_err))
    elif cal.filters:
        print('转换完成: %d 个参数滤波器 -> %s' % (len(cal.filters), out))
    else:
        print('转换完成: 31 段图示 EQ -> %s' % out)


# ---------------------------------------------------------------------------
# Interactive double-click mode (Windows)
# ---------------------------------------------------------------------------

def interactive_main():
    """Interactive prompt when double-clicked on Windows with no arguments."""
    print('============================================================')
    print('  Crescendo 耳机校准转换工具 (.txt / .csv / .peace -> .ceq)')
    print('  支持: AutoEq ParametricEQ / GraphicEQ / Equalizer APO / CSV')
    print('============================================================')
    while True:
        try:
            raw = input('\n请输入校准文件路径（可直接拖入文件后回车，输入 demo 生成示例，直接回车退出）:\n> ')
        except EOFError:
            return 0
        raw = raw.strip().strip('"').strip("'")
        if not raw:
            return 0
        if raw.lower() == 'demo':
            try:
                cal = build_demo_calibration()
                out = 'demo.ceq'
                write_file(out, render_ceq(cal))
                print('已生成演示文件: %s' % os.path.abspath(out))
            except OSError as exc:
                print('错误: 无法写入文件: %s' % exc, file=sys.stderr)
            continue

        if not os.path.exists(raw):
            print('错误: 文件不存在: %s' % raw, file=sys.stderr)
            continue
        try:
            name_in = input('可选：输出耳机名称（直接回车使用文件名）: ').strip()
        except EOFError:
            name_in = ''
        try:
            cal, out = convert_one(raw, name=name_in or None)
            print_conversion_summary(cal, out)
        except (ParseError, OSError, ValueError) as exc:
            print('错误: %s' % exc, file=sys.stderr)


# ---------------------------------------------------------------------------
# CLI
# ---------------------------------------------------------------------------

def build_arg_parser():
    p = argparse.ArgumentParser(
        prog='convert_calibration.py',
        description='将 AutoEq / Equalizer APO / Peace / CSV 等 EQ 导出转换为 '
                    'Crescendo .ceq 耳机校准文件')
    p.add_argument('input', nargs='*',
                   help='输入文件路径（支持多个或拖放；使用 --demo 时省略）')
    p.add_argument('--output', '-o', metavar='OUT',
                   help='输出 .ceq 路径（默认：输入同目录同名 .ceq）')
    p.add_argument('--name', '-n', metavar='NAME',
                   help='覆盖输出文件中的 name 字段')
    p.add_argument('--format', '-f', metavar='FORMAT',
                   choices=['auto', 'autoeq', 'equalizerapo', 'csv', 'peace', 'ceq'],
                   default='auto',
                   help='输入格式（默认 auto 自动探测）')
    p.add_argument('--mode', '-m', metavar='MODE',
                   choices=['peq', 'graphic'],
                   default='peq',
                   help='GraphicEQ/CSV 输出模式：peq 拟合为<=10段PEQ（默认），graphic 输出31段图示点')
    p.add_argument('--overflow', metavar='POLICY',
                   choices=['top', 'truncate', 'refit', 'error'],
                   default='top',
                   help='滤波器超10段处理策略：top 按|gain|保留前10（默认）/ truncate / refit / error')
    p.add_argument('--demo', action='store_true',
                   help='不读取输入，生成演示 demo.ceq 到当前目录')
    p.add_argument('--interactive', '-i', action='store_true',
                   help='进入交互模式（Windows 双击无参数启动时自动进入）')
    return p


def main(argv=None):
    _enable_utf8_console()
    own_console = (argv is None) and _is_own_console()

    if argv is None and len(sys.argv) <= 1 and own_console:
        return interactive_main()

    args = build_arg_parser().parse_args(argv)
    if args.interactive:
        return interactive_main()
    exit_code = 0

    if args.demo:
        cal = build_demo_calibration()
        if args.name:
            cal.name = args.name
        out = args.output or 'demo.ceq'
        try:
            write_file(out, render_ceq(cal))
            print('已生成演示文件: %s' % out)
        except OSError as exc:
            print('错误: 无法写入文件: %s' % exc, file=sys.stderr)
            exit_code = 1
    elif not args.input:
        print('错误: 缺少输入文件（或使用 --demo 生成演示文件）', file=sys.stderr)
        exit_code = 2
    elif args.output and len(args.input) > 1:
        print('错误: 批量转换多个输入文件时不能指定单一 --output 路径', file=sys.stderr)
        exit_code = 2
    else:
        for inpath in args.input:
            try:
                cal, out = convert_one(
                    inpath,
                    outpath=args.output,
                    name=args.name,
                    fmt=args.format,
                    mode=args.mode,
                    overflow=args.overflow,
                )
                print_conversion_summary(cal, out)
            except ParseError as exc:
                print('错误: %s' % exc, file=sys.stderr)
                exit_code = 1
            except OSError as exc:
                print('错误: 无法读取或写入文件: %s' % exc, file=sys.stderr)
                exit_code = 1
            except ValueError as exc:
                print('错误: %s' % exc, file=sys.stderr)
                exit_code = 1

    if own_console:
        try:
            input('\n按回车键退出...')
        except EOFError:
            pass
    return exit_code


if __name__ == '__main__':
    sys.exit(main())
