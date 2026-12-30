# oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
# cores: how many workers the gate scripts start (sourced: `. ci/cores.sh`, then `J=$(cores)`). In a job on the
# fleet's Actions runner, nproc says what the host has (24), but the job's cgroup caps it lower (12 cores: gate
# scaffold 4, oocc issue 286), so cpu.max's quota over its period, rounded up, when it caps below nproc; nproc where
# there is no cap (a desk), and 2 where there is no nproc. As ooe-6502's tools/check.sh cores(); util/bench/bench.py
# reads the same file by the same rule.
cores() {
    n=$(nproc 2>/dev/null) || n=2
    if [ -r /sys/fs/cgroup/cpu.max ] && read -r q p </sys/fs/cgroup/cpu.max && [ "$q" != max ]; then
        case $q$p in
        *[!0-9]*) ;;
        *) [ "$p" -gt 0 ] && c=$(((q + p - 1) / p)) && [ "$c" -ge 1 ] && [ "$c" -lt "$n" ] && n=$c ;;
        esac
    fi
    echo "$n"
}
