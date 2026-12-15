// SPDX-License-Identifier: GPL-2.0
/*
 * fixed_null.bpf.c — виправлена версія bad_null.bpf.c: результат
 * bpf_map_lookup_elem() перевіряється на NULL, тож верифікатор програму
 * приймає. Якщо запису для pid ще немає, його створюють зі значенням 1.
 */
#include <linux/bpf.h>
#include <bpf/bpf_helpers.h>

struct {
        __uint(type, BPF_MAP_TYPE_HASH);
        __uint(max_entries, 64);
        __type(key, __u32);
        __type(value, __u64);
} counts SEC(".maps");

SEC("tracepoint/syscalls/sys_enter_openat")
int fixed_null(void *ctx)
{
        __u32 pid = bpf_get_current_pid_tgid() >> 32;
        __u64 one = 1;
        __u64 *cnt = bpf_map_lookup_elem(&counts, &pid);

        if (cnt) {
                __sync_fetch_and_add(cnt, 1);
                return 0;
        }
        bpf_map_update_elem(&counts, &pid, &one, BPF_NOEXIST);
        return 0;
}

char LICENSE[] SEC("license") = "GPL";
