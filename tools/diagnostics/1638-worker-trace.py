#!/usr/bin/env python3
"""Bramble / PR 1638: bounded scratch-copy startup tracer, not an engine fix.

Build: make -j2 build/litebird && python3 tools/diagnostics/1638-worker-trace.py build
Run:   python3 tools/diagnostics/1638-worker-trace.py run --allocator default
       python3 tools/diagnostics/1638-worker-trace.py run --allocator arena2 --pressure

RUN REQUIRES a dedicated EMPTY cgroup /sys/fs/cgroup/bramble1638-probe, with
memory.max=536870912, memory.swap.max=0, memory.oom.group=1 and user write
permission on cgroup.procs, memory.high and cgroup.kill. The runner validates
these settings; it never changes a parent group or moves any existing process.
An administrator may provision/remove that isolated group. No automatic sudo.
Migration across sibling groups may require explicitly invoking this runner via
sudo; in that case ONLY the pre-exec migration is privileged, and the probe
immediately drops to SUDO_UID/SUDO_GID before executing its binary.

Only the child enters the group. After all eight constructors return, synthetic
--pressure sets memory.high to half the warmup charge for six seconds, then
restores max; memory.max stays 512 MiB. With --wave ready, first wait for all
eight worker handlers to be installed and all ready messages delivered, then
activate pressure and acknowledge the gate before the numbered dispatch wave.
--reclaim is mutually exclusive with --pressure: keep memory.high=max and
use the native driver's 256 MiB anonymous ballast + 256 MiB disk-backed cache
under the unchanged 512 MiB hard cap. A paced read-only cache reader scans at
most 512 MiB for at most six seconds. Load setup is outside message timing. --reclaim-tight uses 352 MiB anonymous
ballast instead, with an additional pre-load RSS headroom guard.
Read-only /proc task wait channels, memory.stat and optional PSI are sampled.
A low-memory simulation can perturb scheduling: it is NOT proof of the old full
run's cause. A late recovery is NOT a passing original five-second assertion.
No production source is edited; copies and generated outputs stay under build/.
"""
import argparse
from collections import Counter
import hashlib
import json
import os
from pathlib import Path
import re
import selectors
import shlex
import subprocess
import time

ROOT = Path(__file__).resolve().parents[2]
BUILD = ROOT / 'build' / 'bramble1638-trace'
GROUP = Path('/sys/fs/cgroup/bramble1638-probe')
HEADER = r'''
#pragma once
#include <chrono>
#include <sys/resource.h>
#include <sys/syscall.h>
#include <unistd.h>
extern "C" bool bramble1638_tracing();
extern "C" void bramble1638_record(const char*,long long,long long,long,long,long,long,long,long long);
class Bramble1638TraceScope {
    using Clock=std::chrono::steady_clock;
    const char* name;
    bool active;
    Clock::time_point start;
    rusage before{};
    static long long cpu(const rusage& r) {
        return (r.ru_utime.tv_sec+r.ru_stime.tv_sec)*1000000LL+r.ru_utime.tv_usec+r.ru_stime.tv_usec;
    }
public:
    explicit Bramble1638TraceScope(const char* n):name(n),active(bramble1638_tracing()) {
        if (active) { start=Clock::now(); if(getrusage(RUSAGE_THREAD,&before)!=0) active=false; }
    }
    ~Bramble1638TraceScope() {
        if(!active) return;
        rusage after{};
        if(getrusage(RUSAGE_THREAD,&after)!=0) return;
        const auto end=Clock::now();
        bramble1638_record(name,
            std::chrono::duration_cast<std::chrono::microseconds>(end-start).count(),cpu(after)-cpu(before),
            after.ru_minflt-before.ru_minflt,after.ru_majflt-before.ru_majflt,
            after.ru_nvcsw-before.ru_nvcsw,after.ru_nivcsw-before.ru_nivcsw,
            syscall(SYS_gettid),std::chrono::duration_cast<std::chrono::microseconds>(end.time_since_epoch()).count());
    }
};
'''


def once(text, old, new):
    if text.count(old) != 1:
        raise RuntimeError('source shape changed: ' + old[:80])
    return text.replace(old, new, 1)


def objects():
    out = subprocess.check_output(['make', '-s', '--no-print-directory',
        "--eval=1638-objs:;@echo $(OBJS)", '1638-objs'], cwd=ROOT, text=True)
    return shlex.split(out)


def build():
    BUILD.mkdir(parents=True, exist_ok=True)
    header = BUILD / 'scopes.hpp'
    if not header.is_file() or header.read_text() != HEADER:
        header.write_text(HEADER)
    replacements = {}
    for name in ('Worker', 'JsInterpreter', 'JsOps'):
        text = (ROOT / 'src' / 'js' / (name+'.cpp')).read_text()
        if name == 'Worker':
            for signature, phase in [
                ('void WorkerObject::start() {', 'worker-start'),
                ('void WorkerObject::worker_thread_main(std::string script_source) {', 'worker-thread-life'),
                ('void WorkerObject::dispatch_page_message(const std::shared_ptr<JsStructuredClone>& message) {', 'owner-dispatch')]:
                text = once(text, signature, signature+'\n    Bramble1638TraceScope trace("'+phase+'");')
            text = once(text, '        std::lock_guard<std::mutex> init_lock(worker_init_mutex());',
                '        std::unique_lock<std::mutex> init_lock(worker_init_mutex(),std::defer_lock);\n'
                '        { Bramble1638TraceScope wait("worker-init-lock-wait"); init_lock.lock(); }')
            text = once(text, '        worker_js_opt.emplace(nullptr);',
                '        { Bramble1638TraceScope ctor("worker-interpreter-ctor"); worker_js_opt.emplace(nullptr); }')
        elif name == 'JsInterpreter':
            text = once(text, 'std::unique_ptr<JsIntrinsics> create_realm() {',
                'std::unique_ptr<JsIntrinsics> create_realm() {\n    Bramble1638TraceScope trace("interpreter-create-realm");')
            text = once(text, '    init_builtins();\n\n    // Everything a script',
                '    { Bramble1638TraceScope trace("interpreter-builtins"); init_builtins(); }\n\n    // Everything a script')
        else:
            text = once(text, 'void JsIntrinsics::install() {',
                'void JsIntrinsics::install() {\n    Bramble1638TraceScope trace("intrinsics-install");')
            start = text.index('void JsIntrinsics::install() {')
            end = text.index('void JsIntrinsics::set_current(', start)
            body, count = re.subn(r'^(    )(install_[a-z_]+)\(\*this\);$',
                lambda m: m[1]+'{ Bramble1638TraceScope stage("'+m[2]+'"); '+m[2]+'(*this); }',
                text[start:end], flags=re.M)
            if count != 13:
                raise RuntimeError('unexpected intrinsics installer shape')
            text = text[:start]+body+text[end:]
        source = BUILD / (name+'.cpp')
        target = BUILD / (name+'.o')
        if not source.is_file() or source.read_text() != text:
            source.write_text(text)
        if not target.is_file() or target.stat().st_mtime < max(source.stat().st_mtime,header.stat().st_mtime):
            subprocess.run(['g++','-std=c++20','-O2','-Wall','-Wextra','-I'+str(ROOT/'include'),
                '-iquote',str(ROOT/'src/js'),'-include',str(header),'-c',str(source),'-o',str(target)],check=True,cwd=ROOT)
        replacements['build/js/'+name+'.o'] = str(target)
    inputs = [replacements.get(p,p) for p in objects()]
    subprocess.run(['g++','-std=c++20','-O2','-Wall','-Wextra','-Werror','-Iinclude',
        'tools/diagnostics/1638-worker-startup.cpp',*inputs,'-o',str(BUILD/'probe')],check=True,cwd=ROOT)
    (BUILD/'source-head.txt').write_text(subprocess.check_output(['git','rev-parse','HEAD'],cwd=ROOT,text=True))
    print('built scratch-copy tracer; production sources unchanged',flush=True)


def read_group(name):
    return (GROUP/name).read_text().strip()


def read_pressure():
    # PSI is optional in some sandbox kernels. Absence is not a zero sample.
    try:
        return read_group('memory.pressure')
    except FileNotFoundError:
        return None


def read_stat():
    return {key:int(value) for key,value in (line.split() for line in read_group('memory.stat').splitlines())}


def run(args):
    # Require an empty, specifically named, hard-capped group. No parent edits.
    for name, expected in [('memory.max','536870912'),('memory.swap.max','0'),('memory.oom.group','1')]:
        if read_group(name) != expected:
            raise RuntimeError('cgroup safety setting mismatch: '+name)
    if read_group('cgroup.procs'):
        raise RuntimeError('dedicated diagnostic cgroup is not empty')
    binary = BUILD/'probe'
    if not binary.is_file():
        raise RuntimeError('build the scratch tracer first')
    (GROUP/'memory.high').write_text('max')
    env = dict(os.environ)
    env.pop('MALLOC_ARENA_MAX',None)
    if args.allocator == 'arena2':
        env['MALLOC_ARENA_MAX'] = '2'
    capped_reclaim = args.reclaim or args.reclaim_tight
    label = args.allocator + ('-reclaim-tight' if args.reclaim_tight else '-reclaim' if args.reclaim else '-pressure' if args.pressure else '-baseline') + ('-ready' if args.wave == 'ready' else '')
    start = time.monotonic()
    # The controller is single-threaded. Drop explicit sudo privileges in the
    # child immediately after migration, before executing any probe code.
    drop_uid = int(os.environ.get('SUDO_UID','0')) if os.geteuid()==0 else None
    drop_gid = int(os.environ.get('SUDO_GID','0')) if os.geteuid()==0 else None
    if os.geteuid()==0 and (not drop_uid or not drop_gid):
        raise RuntimeError('root invocation needs non-root SUDO_UID/SUDO_GID')
    def enter_group():
        fd = os.open(GROUP/'cgroup.procs',os.O_WRONLY)
        os.write(fd,b'0')
        os.close(fd)
        if drop_uid is not None:
            os.setgroups([])
            os.setgid(drop_gid)
            os.setuid(drop_uid)
    selector = selectors.DefaultSelector()
    process = None
    warmup_charge = None
    pressure_started = None
    released = False
    interrupted = False
    buffer = b''
    samples = []
    before_events = read_group('memory.events')
    before_pressure = read_pressure()
    before_stat = read_stat()
    milestones = {}
    try:
        command = [str(binary),'concurrent-ready' if args.wave == 'ready' else 'concurrent']
        if capped_reclaim:
            command.append('--reclaim-tight' if args.reclaim_tight else '--reclaim')
        process = subprocess.Popen(command,cwd=ROOT,env=env,
            stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,preexec_fn=enter_group)
        selector.register(process.stdout,selectors.EVENT_READ)
        with (BUILD/(label+'.log')).open('wb') as log:
            while selector.get_map():
                now = time.monotonic()
                if now-start > 30:
                    interrupted = True
                    (GROUP/'cgroup.kill').write_text('1')
                    break
                if pressure_started is not None and not released and now-pressure_started >= 6:
                    (GROUP/'memory.high').write_text('max')
                    released = True
                    log.write(b'CONTROLLER pressure_released\n')
                    log.flush()
                for key, _ in selector.select(0.02 if capped_reclaim else 0.1):
                    piece = os.read(key.fd,65536)
                    if not piece:
                        selector.unregister(key.fileobj)
                        continue
                    log.write(piece)
                    log.flush()
                    buffer += piece
                    while b'\n' in buffer:
                        line,buffer = buffer.split(b'\n',1)
                        if line.startswith((b'TRACE_GATE',b'TRACE_READY ',b'TRACE_RECLAIM_ACTIVE ',b'TRACE_FIRST_WINDOW ',b'TRACE_RECOVERY ',b'TRACE_RECLAIM_STOP ')):
                            milestones[line.split()[0].decode()] = dict(t=round(time.monotonic()-start,3),
                                stat=read_stat(),events=read_group('memory.events'),high=read_group('memory.high'))
                        if line == b'TRACE_GATE':
                            warmup_charge = int(read_group('memory.current'))
                            process.stdin.write(b'S')
                            process.stdin.flush()
                            if args.wave != 'ready':
                                process.stdin.close()
                            log.write(f'CONTROLLER warmup_charge={warmup_charge} high=max\n'.encode())
                        if args.pressure and line.startswith(b'TRACE_WAVE_CONSTRUCTED '):
                            if warmup_charge is None or pressure_started is not None:
                                raise RuntimeError('unexpected pressure activation marker')
                            high = max(32*1024*1024,warmup_charge//2)
                            (GROUP/'memory.high').write_text(str(high))
                            pressure_started = time.monotonic()
                            log.write(f'CONTROLLER pressure_started high={high}\n'.encode())
                        if args.wave == 'ready' and line.startswith(b'TRACE_WAVE_CONSTRUCTED '):
                            process.stdin.write(b'D')
                            process.stdin.flush()
                            process.stdin.close()
                            log.write(b'CONTROLLER dispatch_ack\n')
                tasks = []
                # Read-only observations. A disappearing task is normal; no ptrace,
                # signal, stack dump, or access to other sandbox processes.
                for task in Path(f'/proc/{process.pid}/task').glob('*'):
                    try:
                        tasks.append(dict(tid=int(task.name),wchan=(task/'wchan').read_text().strip()))
                    except (FileNotFoundError, ProcessLookupError, PermissionError):
                        pass
                samples.append(dict(t=round(now-start,3),charge=int(read_group('memory.current')),
                    events=read_group('memory.events'),pressure=read_pressure(),stat=read_stat(),high=read_group('memory.high'),tasks=tasks))
        rc = process.wait(timeout=3)
    finally:
        (GROUP/'memory.high').write_text('max')
        if process is not None and process.poll() is None:
            (GROUP/'cgroup.kill').write_text('1')
            process.wait(timeout=3)
        selector.close()
        if process is not None:
            process.stdin.close()
            process.stdout.close()
    output = (BUILD/(label+'.log')).read_text()
    window = re.search(r'helper_satisfied=([01])',output)
    strict_window = re.search(r'end_to_end_within_five_seconds=([01])',output)
    recovery = re.search(r'TRACE_RECOVERY done=8\.000 sum=36\.000',output)
    result = dict(original_window_satisfied=bool(int(window[1])) if window else None,
        end_to_end_within_five_seconds=bool(int(strict_window[1])) if strict_window else None,
        recovered_all_eight=bool(recovery),allocator=args.allocator,wave=args.wave,synthetic_pressure=args.pressure,capped_reclaim=capped_reclaim,reclaim_ballast_mib=352 if args.reclaim_tight else 256 if args.reclaim else 0,returncode=rc,
        interrupted=interrupted,seconds=round(time.monotonic()-start,3),
        peak_sampled_charge=max((s['charge'] for s in samples),default=0),
        before_events=before_events,after_events=read_group('memory.events'),
        before_pressure=before_pressure,after_pressure=read_pressure(),
        before_stat=before_stat,after_stat=read_stat(),
        sampled_wait_channels=dict(Counter(task['wchan'] for sample in samples for task in sample['tasks'])),
        source_head=(BUILD/'source-head.txt').read_text().strip(),probe_uid=drop_uid if drop_uid is not None else os.getuid(),
        diagnostic_source_sha256={name:hashlib.sha256((ROOT/'tools/diagnostics'/name).read_bytes()).hexdigest()
            for name in ('1638-worker-trace.py','1638-worker-startup.cpp')})
    (BUILD/(label+'.json')).write_text(json.dumps(dict(result=result,milestones=milestones,samples=samples),indent=2)+'\n')
    print(json.dumps(result),flush=True)
    for line in output.splitlines():
        if line.startswith(('TRACE_GATE','TRACE_READY','TRACE_RECLAIM_','TRACE_WAVE_','TRACE_FIRST_','TRACE_RECOVERY','CONTROLLER','bounded diagnostic')):
            print(line,flush=True)
    if rc or interrupted:
        raise SystemExit(rc or 1)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest='command',required=True)
    sub.add_parser('build')
    runner = sub.add_parser('run')
    runner.add_argument('--allocator',choices=('default','arena2'),default='default')
    pressure = runner.add_mutually_exclusive_group()
    pressure.add_argument('--pressure',action='store_true')
    pressure.add_argument('--reclaim',action='store_true')
    pressure.add_argument('--reclaim-tight',action='store_true')
    runner.add_argument('--wave',choices=('startup','ready'),default='startup')
    args = parser.parse_args()
    if args.command == 'build':
        build()
    else:
        run(args)


if __name__ == '__main__':
    main()
