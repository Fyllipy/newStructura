#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
Fase 6 — Executor em lote sem interface (headless) para CalculiX 2.21 e Mecway 28 CLI.
Registra o tempo exato de cada caso em timing.json e interrompe qualquer caso > 30 min (1800 s).
"""

import ctypes
import json
import os
import subprocess
import sys
import time

CCX_EXE = r"C:\Program Files\Mecway\ccx\ccx.exe"
MECWAY_EXE = r"C:\Program Files\Mecway\mecway.exe"
TIMEOUT_SEC = 1800   # 30 min maximo por caso
CREATE_NO_WINDOW = 0x08000000 if os.name == 'nt' else 0


def short_path(path):
    path = os.path.abspath(path)
    buf = ctypes.create_unicode_buffer(1024)
    n = ctypes.windll.kernel32.GetShortPathNameW(path, buf, 1024)
    return buf.value if n else path


def get_ccx_version():
    proc = subprocess.run([CCX_EXE, '-v'], capture_output=True, text=True, creationflags=CREATE_NO_WINDOW)
    out = (proc.stdout + '\n' + proc.stderr).strip()
    return out.splitlines()[0] if out else 'desconhecida'


def run_case(case_dir, run_mecway_internal=False):
    case_id = os.path.basename(case_dir.rstrip('/\\'))
    meta_path = os.path.join(case_dir, f'{case_id}_meta.json')
    with open(meta_path, encoding='utf-8') as f:
        meta = json.load(f)

    env = os.environ.copy()
    env['OMP_NUM_THREADS'] = '4'

    # Usa caminho 8.3 para evitar qualquer problema com acento no nome de usuario do Windows ('Joao' com til)
    short_dir = short_path(case_dir)
    t0 = time.perf_counter()
    try:
        proc = subprocess.run(
            [CCX_EXE, '-i', case_id],
            cwd=short_dir,
            env=env,
            capture_output=True,
            text=True,
            timeout=TIMEOUT_SEC,
            creationflags=CREATE_NO_WINDOW,
        )
        ccx_sec = time.perf_counter() - t0
        with open(os.path.join(case_dir, f'{case_id}_ccx.log'), 'w', encoding='utf-8') as flog:
            flog.write(proc.stdout + '\n' + proc.stderr)
        ccx_ok = (proc.returncode == 0) and ('Job finished' in proc.stdout or os.path.exists(os.path.join(case_dir, f'{case_id}.dat')))
        status = 'OK' if ccx_ok else f'ERRO_CCX({proc.returncode})'
    except subprocess.TimeoutExpired:
        ccx_sec = time.perf_counter() - t0
        status = 'TIMEOUT_30MIN'

    mw_sec = None
    mw_status = None
    if run_mecway_internal and meta.get('specimen_type') == 'cantilever':
        liml_83 = short_path(os.path.join(case_dir, f'{case_id}.liml'))
        py_83 = short_path(os.path.join(case_dir, f'{case_id}_mw_extract.py'))
        out_csv = os.path.join(case_dir, f'{case_id}_mw_internal.csv')
        if os.path.exists(out_csv):
            os.remove(out_csv)
        tm0 = time.perf_counter()
        try:
            subprocess.run(
                [MECWAY_EXE, liml_83, 'script', py_83],
                cwd=short_dir,
                timeout=25,
                creationflags=CREATE_NO_WINDOW,
            )
            mw_sec = time.perf_counter() - tm0
            mw_status = 'OK' if os.path.exists(out_csv) else 'SEM_CSV'
        except subprocess.TimeoutExpired:
            mw_sec = time.perf_counter() - tm0
            mw_status = 'TIMEOUT'

    rec = {
        'case_id': case_id,
        'etapa': meta['etapa'],
        'ccx_seconds': round(ccx_sec, 3),
        'ccx_status': status,
        'mecway_internal_seconds': round(mw_sec, 3) if mw_sec is not None else None,
        'mecway_internal_status': mw_status,
    }
    with open(os.path.join(case_dir, f'{case_id}_timing.json'), 'w', encoding='utf-8') as f:
        json.dump(rec, f, indent=2)
    print(f"[run] {case_id}: CCX={ccx_sec:.2f}s ({status})" + (f" | Mecway={mw_sec:.2f}s ({mw_status})" if mw_sec is not None else ''))
    return rec


def main():
    root = sys.argv[1]
    etapa_filter = int(sys.argv[2]) if len(sys.argv) > 2 else None
    case_filter = sys.argv[3] if len(sys.argv) > 3 else None

    ver = get_ccx_version()
    print(f"[info] CalculiX path: {CCX_EXE} | version: {ver}")
    print(f"[info] Mecway path:   {MECWAY_EXE}")

    timings = []
    for d in sorted(os.listdir(root)):
        if case_filter and d != case_filter:
            continue
        cdir = os.path.join(root, d)
        meta_p = os.path.join(cdir, f'{d}_meta.json')
        if not os.path.exists(meta_p):
            continue
        with open(meta_p, encoding='utf-8') as f:
            m = json.load(f)
        if etapa_filter is not None and int(m['etapa']) != etapa_filter:
            continue
        timings.append(run_case(cdir, run_mecway_internal=(int(m['etapa']) == 0)))

    summary_timing = {
        'ccx_exe': CCX_EXE,
        'ccx_version': ver,
        'mecway_exe': MECWAY_EXE,
        'runs': timings,
    }
    with open(os.path.join(root, 'timings_last_run.json'), 'w', encoding='utf-8') as f:
        json.dump(summary_timing, f, indent=2)
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
