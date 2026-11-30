"""Run the Stage 5 real-device matrix and summarise it into one report.

Every configuration the machine actually offers is measured; anything the
endpoint refuses is recorded as a refusal with the device's own answer, never
silently skipped or counted as measured. Three rotated rounds per configuration,
as run_realtime_probe already does, so one lucky block cannot flatter a tier.
"""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess
import sys

PROBE = Path(r'D:\Anyvoc\build\AnyvocRealtimeProbe_artefacts\Release\AnyvocRealtimeProbe.exe')
RUNNER = Path(r'D:\Anyvoc\scripts\run_realtime_probe.py')


def last_line(text):
    lines = [line for line in (text or '').strip().splitlines() if line.strip()]
    return lines[-1] if lines else ''


def run_config(output_root, rate, block, cases, seconds, warmup, rounds):
    target = output_root / f'r{rate}-b{block}'
    command = [sys.executable, str(RUNNER),
               '--exe', str(PROBE),
               '--output', str(target),
               '--sample-rate', str(rate),
               '--buffer-size', str(block),
               '--seconds', str(seconds),
               '--warmup', str(warmup),
               '--rounds', str(rounds),
               '--cases', ','.join(cases)]
    return target, subprocess.run(command, capture_output=True, text=True)


def collect(target):
    """Read a finished suite directory into per-case timing figures."""
    manifest = target / 'suite-manifest.json'
    if not manifest.exists():
        return None
    suite = json.loads(manifest.read_text(encoding='utf-8'))
    cases = {}
    refusals = []
    for run in suite.get('runs', []):
        name = run.get('case')
        status = run.get('status')
        if status != 'valid':
            # Keep the probe's own words: a refusal must stay auditable.
            refusals.append({'case': name, 'status': status,
                             'failure': (run.get('failure') or {}).get('message', '')})
            continue
        artifact = target / f"round-{run['round']}-{name}.json"
        if not artifact.exists():
            candidates = sorted(target.glob(f"round-{run['round']}-{name}*"))
            if not candidates:
                refusals.append({'case': name, 'status': 'artifact_missing', 'failure': ''})
                continue
            artifact = candidates[0]
        data = json.loads(artifact.read_text(encoding='utf-8'))
        summary = data.get('summary', {})
        process = summary.get('process', {}) or {}
        cases.setdefault(name, []).append({
            'round': run['round'],
            'actual_sample_rate': (data.get('actual') or {}).get('sample_rate'),
            'actual_buffer_size': (data.get('actual') or {}).get('buffer_size'),
            'output_latency_samples': (data.get('actual') or {}).get('output_latency_samples'),
            'process_mean_ms': process.get('mean_ms'),
            'process_p99_ms': process.get('p99_ms'),
            'process_max_ms': process.get('max_ms'),
            'over_budget_callbacks': process.get('over_budget_callbacks'),
            'manager_estimated_overruns': (data.get('device_xruns') or {}).get('manager_estimated_overruns'),
            'rms': summary.get('rms'),
            'peak': summary.get('peak'),
            'nonfinite_samples': summary.get('nonfinite_samples'),
        })
    return {'complete': suite.get('complete'), 'cases': cases, 'refusals': refusals}


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--seconds', type=int, default=20)
    parser.add_argument('--warmup', type=int, default=3)
    parser.add_argument('--rounds', type=int, default=3)
    parser.add_argument('--rates', default='44100,48000,88200,96000')
    parser.add_argument('--blocks', default='64,128,256,512')
    parser.add_argument('--cases', default='quality-draft,quality-normal,quality-high')
    args = parser.parse_args()
    args.output = args.output.resolve()
    args.output.mkdir(parents=True, exist_ok=True)

    rates = [int(v) for v in args.rates.split(',') if v.strip()]
    blocks = [int(v) for v in args.blocks.split(',') if v.strip()]
    cases = [v.strip() for v in args.cases.split(',') if v.strip()]

    entries = []
    for rate in rates:
        for block in blocks:
            target, _ = run_config(args.output, rate, block, cases, args.seconds, args.warmup, args.rounds)
            collected = collect(target)
            if collected is None:
                entries.append({'requested_sample_rate': rate, 'requested_buffer_size': block,
                                'status': 'refused', 'refusal': 'suite manifest missing'})
                print(f'REFUSED {rate} Hz / {block}: suite manifest missing', flush=True)
                continue
            if not collected['cases']:
                first = collected['refusals'][0] if collected['refusals'] else {}
                probe_line = ''
                for stray in sorted(target.glob('*.stderr.txt')):
                    probe_line = last_line(stray.read_text(encoding='utf-8', errors='replace'))
                    if probe_line:
                        break
                entries.append({'requested_sample_rate': rate, 'requested_buffer_size': block,
                                'status': 'refused',
                                'refusal': probe_line or first.get('failure') or first.get('status', 'no valid runs')})
                print(f'REFUSED {rate} Hz / {block}: {first.get("failure") or first.get("status")}', flush=True)
                continue
            entries.append({'requested_sample_rate': rate, 'requested_buffer_size': block,
                            'status': 'measured' if collected['complete'] else 'partial',
                            'cases': collected['cases'], 'refusals': collected['refusals']})
            print(f"MEASURED {rate} Hz / {block} "
                  f"(actual {(list(collected['cases'].values())[0][0])['actual_sample_rate']})", flush=True)

    measured = [e for e in entries if e['status'] in ('measured', 'partial')]
    report = {
        'report_version': 1,
        'generated_by': 'scripts/run_quality_matrix.py',
        'anyvoc_version': '0.27.0',
        'probe_sha256': hashlib.sha256(PROBE.read_bytes()).hexdigest(),
        'method': 'WASAPI shared output only, stream held at zero; three rotated rounds per case; '
                  'each configuration is its own process so no state carries over. A configuration the '
                  'endpoint refuses is recorded with the device\'s own refusal text and is not counted '
                  'as a measurement',
        'seconds_per_case': args.seconds,
        'warmup_seconds': args.warmup,
        'rounds': args.rounds,
        'cases': cases,
        'configurations': entries,
        'measured_count': len(measured),
        'refused_count': len(entries) - len(measured),
    }
    (args.output / 'quality-matrix.json').write_text(json.dumps(report, indent=2), encoding='utf-8')
    print(f'MATRIX COMPLETE: {len(measured)} measured, {len(entries) - len(measured)} refused')
    return 0


if __name__ == '__main__':
    sys.exit(main())
