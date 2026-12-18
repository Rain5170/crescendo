#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""selftest.py

Comprehensive verification suite for convert_calibration.py.

Covers:
  1. Round-trip stability for all sample .ceq files (valid inputs).
  2. GraphicEQ / Equalizer APO / CSV -> <=10 PEQ fitting accuracy (max & RMS dB).
  3. Peace JSON and legacy 31-band graphic mode.
  4. Invalid / missing-field rejection (ParseError & CLI exit code 1).
  5. Out-of-range & boundary clamping with stderr warnings.
  6. >10 filter handling across all documented overflow policies (top/truncate/refit/error).
  7. End-to-end CLI invocation checks.

Usage:
    python selftest.py
"""

import contextlib
import io
import os
import subprocess
import sys
import tempfile

# Make the sibling module importable regardless of the current directory.
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

import convert_calibration as cc  # noqa: E402


def approx(a, b, tol=1e-6):
    return abs(a - b) <= tol


def capture_call(fn, *args, **kwargs):
    """Run *fn* capturing stdout and stderr."""
    out_buf = io.StringIO()
    err_buf = io.StringIO()
    with contextlib.redirect_stdout(out_buf), contextlib.redirect_stderr(err_buf):
        res = fn(*args, **kwargs)
    return res, out_buf.getvalue(), err_buf.getvalue()


def check_roundtrip(path, expected):
    text = cc.read_file(path)
    cal1 = cc.parse_line_based(text, path)
    rendered, _, _ = capture_call(cc.render_ceq, cal1)
    cal2 = cc.parse_line_based(rendered, path)

    exp_preamp, exp_filters, exp_points = expected
    ok = True
    if cal1.preamp is None:
        print('FAIL %s: 没有读到 preamp' % path)
        ok = False
    elif not approx(cal1.preamp, exp_preamp, 0.06):
        print('FAIL %s: preamp 期望 %.2f 实际 %.2f'
              % (path, exp_preamp, cal1.preamp))
        ok = False
    if len(cal1.filters) != exp_filters:
        print('FAIL %s: 滤波器数期望 %d 实际 %d'
              % (path, exp_filters, len(cal1.filters)))
        ok = False
    if len(cal1.graphic_points) != exp_points:
        print('FAIL %s: 图示点数期望 %d 实际 %d'
              % (path, exp_points, len(cal1.graphic_points)))
        ok = False

    if cal1.preamp is not None and cal2.preamp is not None:
        if not approx(cal1.preamp, cal2.preamp, 0.06):
            print('FAIL %s: 往返 preamp 不一致 (%.2f vs %.2f)'
                  % (path, cal1.preamp, cal2.preamp))
            ok = False
    if len(cal1.filters) != len(cal2.filters):
        print('FAIL %s: 往返滤波器数不一致' % path)
        ok = False
    else:
        for a, b in zip(cal1.filters, cal2.filters):
            if (a[0] != b[0] or not approx(a[1], b[1], 0.01)
                    or not approx(a[2], b[2], 0.06)
                    or not approx(a[3], b[3], 0.01)):
                print('FAIL %s: 往返滤波器不一致 %r vs %r' % (path, a, b))
                ok = False
                break
    if len(cal1.graphic_points) != len(cal2.graphic_points):
        print('FAIL %s: 往返图示点数不一致' % path)
        ok = False
    else:
        for a, b in zip(cal1.graphic_points, cal2.graphic_points):
            if not approx(a[0], b[0], 0.01) or not approx(a[1], b[1], 0.06):
                print('FAIL %s: 往返图示点不一致 %r vs %r' % (path, a, b))
                ok = False
                break

    if ok:
        print('PASS roundtrip %s (preamp=%s, filters=%d, points=%d)'
              % (os.path.basename(path), cc.fmt_gain(cal1.preamp),
                 len(cal1.filters), len(cal1.graphic_points)))
    return ok


def check_graphiceq_fitting():
    """Verify GraphicEQ / CSV -> <=10 PEQ fitting meets max/RMS error thresholds."""
    cases = [
        (os.path.join(HERE, 'samples', 'equalizerapo_GraphicEQ.txt'), 0.5, 0.2),
        (os.path.join(HERE, 'samples', 'generic_freq_gain.csv'), 0.5, 0.2),
        (os.path.join(HERE, 'samples', 'Sennheiser_HD_600_GraphicEQ.txt'), 1.0, 0.3),
    ]
    all_ok = True
    for path, max_thresh, rms_thresh in cases:
        text = cc.read_file(path)
        cal = cc.load(text, path, 'auto')
        rendered, _, _ = capture_call(cc.render_ceq, cal, mode='peq')
        if not (1 <= len(cal.filters) <= 10):
            print('FAIL fitting %s: fitted bands=%d (expected 1..10)'
                  % (os.path.basename(path), len(cal.filters)))
            all_ok = False
            continue
        if cal.fit_stats is None:
            print('FAIL fitting %s: missing fit_stats' % os.path.basename(path))
            all_ok = False
            continue
        _, n_bands, max_err, rms_err = cal.fit_stats
        if max_err > max_thresh or rms_err > rms_thresh:
            print('FAIL fitting %s: max_err=%.2f (<=%.2f), rms_err=%.2f (<=%.2f)'
                  % (os.path.basename(path), max_err, max_thresh, rms_err, rms_thresh))
            all_ok = False
            continue
        if 'Fitted' not in rendered or 'max_err=' not in rendered:
            print('FAIL fitting %s: fitting comment missing from .ceq'
                  % os.path.basename(path))
            all_ok = False
            continue
        print('PASS fitting %s (bands=%d, max_err=%.2f dB, rms_err=%.2f dB)'
              % (os.path.basename(path), n_bands, max_err, rms_err))
    return all_ok


def check_graphic_mode_and_peace():
    """Verify --mode graphic (31 bands) and Peace JSON parsing."""
    all_ok = True
    geq_path = os.path.join(HERE, 'samples', 'equalizerapo_GraphicEQ.txt')
    cal = cc.load(cc.read_file(geq_path), geq_path, 'auto')
    rendered, _, _ = capture_call(cc.render_ceq, cal, mode='graphic')
    cal_g = cc.parse_line_based(rendered, 'graphic.ceq')
    if len(cal_g.graphic_points) != 31 or len(cal_g.filters) != 0:
        print('FAIL graphic mode: expected 31 points and 0 filters, got %d/%d'
              % (len(cal_g.graphic_points), len(cal_g.filters)))
        all_ok = False
    else:
        print('PASS graphic mode (31 points)')

    peace_text = ('{"preamp": -2.5, "frequencies": [100, 1000, 10000], '
                  '"gains": [-2.0, 1.5, -1.0]}')
    cal_p = cc.load(peace_text, 'test.peace', 'auto')
    rendered_p, _, _ = capture_call(cc.render_ceq, cal_p, mode='peq')
    cal_p2 = cc.parse_line_based(rendered_p, 'test.ceq')
    if not (1 <= len(cal_p2.filters) <= 10):
        print('FAIL peace json: expected 1..10 fitted filters, got %d' % len(cal_p2.filters))
        all_ok = False
    else:
        print('PASS peace json (fitted %d filters)' % len(cal_p2.filters))
    return all_ok


def check_invalid_inputs():
    """Verify missing fields and malformed inputs raise ParseError."""
    bad_cases = [
        ('missing_fc', 'Filter 1: ON PK Gain 2.0 dB Q 1.0'),
        ('missing_gain_pk', 'Filter 1: ON PK Fc 1000 Hz Q 1.0'),
        ('missing_q_pk', 'Filter 1: ON PK Fc 1000 Hz Gain 2.0 dB'),
        ('missing_ceq_field', 'filter: PK 1000 2.0'),
        ('extra_ceq_field', 'filter: PK 1000 2.0 1.0 99'),
        ('unknown_type', 'Filter 1: ON XYZ Fc 1000 Hz Gain 2.0 dB Q 1.0'),
        ('empty_preamp', 'Preamp:\nFilter 1: ON PK Fc 1000 Hz Gain 1.0 dB Q 1.0'),
        ('odd_graphiceq', 'GraphicEQ: 20 -1.0; 100'),
        ('garbage_text', 'hello world without calibration data'),
        ('empty_file', ''),
    ]
    all_ok = True
    for name, text in bad_cases:
        try:
            cal = cc.load(text, name + '.txt', 'auto')
            capture_call(cc.render_ceq, cal)
            print('FAIL invalid %s: expected ParseError but succeeded' % name)
            all_ok = False
        except cc.ParseError:
            print('PASS invalid %s (rejected)' % name)
    return all_ok


def check_boundary_clamping():
    """Verify out-of-range values are clamped to [20..20000 Hz, -20..+12 dB, 0.1..30 Q] with warnings."""
    text = '\n'.join([
        'Preamp: -30.0 dB',
        'Filter 1: OFF PK Fc 500 Hz Gain 5.0 dB Q 1.0',
        'Filter 2: ON PK Fc 5 Hz Gain 20.0 dB Q 0.02',
        'Filter 3: ON PK Fc 25000 Hz Gain -25.0 dB Q 50.0',
        'Filter 4: ON AP Fc 200 Hz Gain 5.0 dB Q 0.70',
    ])
    cal, _, err_load = capture_call(cc.load, text, 'boundary.txt', 'auto')
    rendered, _, err_render = capture_call(cc.render_ceq, cal)
    warnings = err_load + err_render
    cal_out = cc.parse_line_based(rendered, 'out.ceq')

    ok = True
    if not approx(cal_out.preamp, -20.0, 0.01):
        print('FAIL boundary preamp: expected -20.0 got %r' % cal_out.preamp)
        ok = False
    if len(cal_out.filters) != 3:
        print('FAIL boundary filter count: expected 3 (OFF skipped) got %d' % len(cal_out.filters))
        ok = False
    else:
        f0, f1, f2 = cal_out.filters
        if f0 != ('PK', 20.0, 12.0, 0.1):
            print('FAIL boundary low clamp: got %r' % (f0,))
            ok = False
        if f1 != ('PK', 20000.0, -20.0, 30.0):
            print('FAIL boundary high clamp: got %r' % (f1,))
            ok = False
        if f2 != ('AP', 200.0, 0.0, 0.7):
            print('FAIL boundary AP zero-gain: got %r' % (f2,))
            ok = False
    if '警告:' not in warnings or 'preamp' not in warnings:
        print('FAIL boundary warnings missing: %r' % warnings)
        ok = False
    if ok:
        print('PASS boundary clamping & OFF skip (warnings emitted)')
    return ok


def check_overflow_filters():
    """Verify >10 filter handling across top, truncate, refit, and error policies."""
    lines = ['Preamp: -4.0 dB']
    # 12 filters: indices 0,1 have tiny gain 0.1 and 0.2; indices 2..11 have gains 1.0..5.5
    gains = [0.1, 0.2, 1.0, -1.5, 2.0, -2.5, 3.0, -3.5, 4.0, -4.5, 5.0, -5.5]
    freqs = [25, 40, 63, 100, 200, 400, 800, 1600, 3200, 6400, 10000, 14000]
    for idx, (f, g) in enumerate(zip(freqs, gains), 1):
        lines.append('Filter %d: ON PK Fc %d Hz Gain %.1f dB Q 1.41' % (idx, f, g))
    text = '\n'.join(lines)

    all_ok = True
    # 1. Default 'top': keeps 10 filters with largest |gain| (drops 25Hz and 40Hz)
    cal_top = cc.load(text, 'over12.txt', 'auto')
    rendered_top, _, err_top = capture_call(cc.render_ceq, cal_top, overflow='top')
    cal_top_out = cc.parse_line_based(rendered_top, 'out.ceq')
    if len(cal_top_out.filters) != 10 or cal_top_out.filters[0][1] != 63.0 or '警告:' not in err_top:
        print('FAIL overflow=top: count=%d first_fc=%s err=%r'
              % (len(cal_top_out.filters),
                 cal_top_out.filters[0][1] if cal_top_out.filters else None,
                 err_top))
        all_ok = False
    else:
        print('PASS overflow=top (12 -> 10 by |gain|)')

    # 2. 'truncate': keeps first 10 filters (25..6400 Hz)
    cal_trunc = cc.load(text, 'over12.txt', 'auto')
    rendered_trunc, _, err_trunc = capture_call(cc.render_ceq, cal_trunc, overflow='truncate')
    cal_trunc_out = cc.parse_line_based(rendered_trunc, 'out.ceq')
    if len(cal_trunc_out.filters) != 10 or cal_trunc_out.filters[-1][1] != 6400.0 or '警告:' not in err_trunc:
        print('FAIL overflow=truncate')
        all_ok = False
    else:
        print('PASS overflow=truncate (12 -> first 10)')

    # 3. 'refit': merges 12 filters into <=10 PEQ bands
    cal_refit = cc.load(text, 'over12.txt', 'auto')
    rendered_refit, _, err_refit = capture_call(cc.render_ceq, cal_refit, overflow='refit')
    cal_refit_out = cc.parse_line_based(rendered_refit, 'out.ceq')
    if not (1 <= len(cal_refit_out.filters) <= 10) or '警告:' not in err_refit:
        print('FAIL overflow=refit')
        all_ok = False
    else:
        print('PASS overflow=refit (12 -> %d merged PEQ bands)' % len(cal_refit_out.filters))

    # 4. 'error': rejects >10 filters
    cal_err = cc.load(text, 'over12.txt', 'auto')
    try:
        capture_call(cc.render_ceq, cal_err, overflow='error')
        print('FAIL overflow=error: expected ParseError')
        all_ok = False
    except cc.ParseError:
        print('PASS overflow=error (rejected)')

    return all_ok


def check_cli_end_to_end():
    """Run convert_calibration.py as a real subprocess (with UTF-8 output)."""
    script = os.path.join(HERE, 'convert_calibration.py')
    all_ok = True
    with tempfile.TemporaryDirectory() as tmp:
        demo_out = os.path.join(tmp, 'sub_demo.ceq')
        r1 = subprocess.run(
            [sys.executable, script, '--demo', '-o', demo_out],
            capture_output=True, text=True, encoding='utf-8', stdin=subprocess.DEVNULL,
        )
        if r1.returncode != 0 or not os.path.exists(demo_out):
            print('FAIL CLI --demo: rc=%d stderr=%r' % (r1.returncode, r1.stderr))
            all_ok = False
        else:
            print('PASS CLI --demo')

        r2 = subprocess.run(
            [sys.executable, script],
            capture_output=True, text=True, encoding='utf-8', stdin=subprocess.DEVNULL,
        )
        if r2.returncode != 2:
            print('FAIL CLI no-input: expected rc=2 got %d' % r2.returncode)
            all_ok = False
        else:
            print('PASS CLI no-input (rc=2)')

        bad_file = os.path.join(tmp, 'bad.txt')
        cc.write_file(bad_file, 'Filter 1: ON PK Fc 1000 Hz\n')
        r3 = subprocess.run(
            [sys.executable, script, bad_file],
            capture_output=True, text=True, encoding='utf-8', stdin=subprocess.DEVNULL,
        )
        if r3.returncode != 1:
            print('FAIL CLI invalid input: expected rc=1 got %d' % r3.returncode)
            all_ok = False
        else:
            print('PASS CLI invalid input (rc=1)')

        geq_in = os.path.join(HERE, 'samples', 'equalizerapo_GraphicEQ.txt')
        geq_out = os.path.join(tmp, 'geq_fit.ceq')
        r4 = subprocess.run(
            [sys.executable, script, geq_in, '-o', geq_out],
            capture_output=True, text=True, encoding='utf-8', stdin=subprocess.DEVNULL,
        )
        if r4.returncode != 0 or '最大误差' not in r4.stdout or 'RMS 误差' not in r4.stdout:
            print('FAIL CLI GraphicEQ fit: rc=%d stdout=%r stderr=%r'
                  % (r4.returncode, r4.stdout, r4.stderr))
            all_ok = False
        else:
            print('PASS CLI GraphicEQ fit (%s)' % r4.stdout.strip())

        sample_in = os.path.join(HERE, 'samples', 'autoeq_ParametricEQ.txt')
        # Copy into tmp so interactive mode writes output inside tmp
        tmp_in = os.path.join(tmp, 'interactive_test.txt')
        cc.write_file(tmp_in, cc.read_file(sample_in))
        r5 = subprocess.run(
            [sys.executable, script, '-i'],
            input='"%s"\nTest Interactive\n\n' % tmp_in,
            capture_output=True, text=True, encoding='utf-8',
        )
        tmp_out = os.path.join(tmp, 'interactive_test.ceq')
        if r5.returncode != 0 or not os.path.exists(tmp_out):
            print('FAIL CLI interactive: rc=%d stdout=%r stderr=%r'
                  % (r5.returncode, r5.stdout, r5.stderr))
            all_ok = False
        else:
            print('PASS CLI interactive mode')
    return all_ok


def main():
    cc._enable_utf8_console()
    results = []

    # 1. Sample round-trip checks
    sample_cases = [
        (os.path.join(HERE, 'demo.ceq'), (-4.0, 4, 0)),
        (os.path.join(HERE, 'samples', 'autoeq_ParametricEQ.ceq'), (-4.2, 6, 0)),
        (os.path.join(HERE, 'samples', 'Sennheiser_HD_600_ParametricEQ.ceq'), (-6.1, 10, 0)),
        (os.path.join(HERE, 'samples', 'Sony_WH-1000XM4_ParametricEQ.ceq'), (-6.6, 10, 0)),
        (os.path.join(HERE, 'samples', 'equalizerapo_GraphicEQ.ceq'), (-6.3, 4, 0)),
        (os.path.join(HERE, 'samples', 'generic_freq_gain.ceq'), (0.0, 6, 0)),
        (os.path.join(HERE, 'samples', 'Sennheiser_HD_600_GraphicEQ.ceq'), (-4.5, 10, 0)),
    ]
    for path, expected in sample_cases:
        if not os.path.exists(path):
            print('MISSING %s' % path)
            results.append(False)
            continue
        results.append(check_roundtrip(path, expected))

    # 2. GraphicEQ / CSV PEQ fitting accuracy
    results.append(check_graphiceq_fitting())
    # 3. Graphic mode + Peace JSON
    results.append(check_graphic_mode_and_peace())
    # 4. Invalid / missing fields
    results.append(check_invalid_inputs())
    # 5. Boundary / out-of-range clamping
    results.append(check_boundary_clamping())
    # 6. >10 filters
    results.append(check_overflow_filters())
    # 7. CLI subprocess checks
    results.append(check_cli_end_to_end())

    print('')
    passed = sum(1 for r in results if r)
    failed = len(results) - passed
    print('总计: %d 通过 / %d 失败' % (passed, failed))
    return 0 if all(results) else 1


if __name__ == '__main__':
    sys.exit(main())
