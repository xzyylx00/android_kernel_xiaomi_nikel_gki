// SPDX-License-Identifier: GPL-2.0
/*
 * nikel-hps - userspace hotplug scheduler for the MT6797 nikel port.
 *
 * The vendor 3.18 driver (mt_hotplug_strategy_*) cannot be ported to GKI
 * 6.6 without touching KMI.  This daemon only uses stable userspace
 * interfaces:
 *
 *   /sys/devices/system/cpu/present
 *   /sys/devices/system/cpu/online
 *   /sys/devices/system/cpu/cpuN/online        (CPU 8/9 only)
 *   /proc/stat
 *   /proc/loadavg
 *   /data/misc/nikel-hps/{config,mode,status,pid}
 *
 * All A53 cores (0-7) are left online.  The A72 cluster (8-9) is the only
 * thing this daemon hotplugs, matching the vendor HPS base/limit policy
 * (little_num_base_perf_serv=4, big base=0).
 */
#define _GNU_SOURCE

#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <signal.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#ifdef __ANDROID__
#include <sys/system_properties.h>
#endif

#include "hps_policy.h"

#define HPS_VERSION "1.0"
#define HPS_TAG "nikel-hps"
#define HPS_DEFAULT_STATE_DIR "/data/misc/nikel-hps"
#define HPS_MAX_CPUS 16
#define HPS_A53_MASK 0xffULL
#define HPS_A72_MASK 0x300ULL
#define HPS_BACKOFF_MS 60000ULL

struct hps_ctx {
	char state_dir[PATH_MAX];
	char sys_root[PATH_MAX];
	char proc_stat[PATH_MAX];
	char proc_loadavg[PATH_MAX];
	int no_wait_boot;
	int log_stderr;
	int cli_dry_run;
	int apply_once;
	int once_samples;
};

struct cpu_sample {
	unsigned long long busy;
	unsigned long long idle;
	int valid;
};

struct cfg_key {
	const char *name;
	size_t offset;
};

static const struct cfg_key cfg_keys[] = {
	{ "enabled", offsetof(struct hps_cfg, enabled) },
	{ "dry_run", offsetof(struct hps_cfg, dry_run) },
	{ "sample_ms", offsetof(struct hps_cfg, sample_ms) },
	{ "start_delay_s", offsetof(struct hps_cfg, start_delay_s) },
	{ "max_boot_wait_s", offsetof(struct hps_cfg, max_boot_wait_s) },
	{ "up_pct", offsetof(struct hps_cfg, up_pct) },
	{ "down_pct", offsetof(struct hps_cfg, down_pct) },
	{ "up_samples", offsetof(struct hps_cfg, up_samples) },
	{ "down_samples", offsetof(struct hps_cfg, down_samples) },
	{ "dwell_ms", offsetof(struct hps_cfg, dwell_ms) },
	{ "offline_cooldown_ms",
	  offsetof(struct hps_cfg, offline_cooldown_ms) },
	{ "max_changes_per_min",
	  offsetof(struct hps_cfg, max_changes_per_min) },
	{ "a72_enabled", offsetof(struct hps_cfg, a72_enabled) },
	{ "status_interval_s", offsetof(struct hps_cfg, status_interval_s) },
	{ "log_actions", offsetof(struct hps_cfg, log_actions) },
};

static const char *cfg_key_names[] = {
	"enabled", "dry_run", "sample_ms", "start_delay_s",
	"max_boot_wait_s", "up_pct", "down_pct", "up_samples",
	"down_samples", "dwell_ms", "offline_cooldown_ms",
	"max_changes_per_min", "a72_enabled", "status_interval_s",
	"log_actions",
};

static struct hps_ctx g_ctx;
static struct hps_cfg g_cfg;
static struct hps_policy g_policy;

static volatile sig_atomic_t g_stop;
static volatile sig_atomic_t g_reload;

static struct cpu_sample g_prev[HPS_MAX_CPUS];
static int g_prev_valid[HPS_MAX_CPUS];
static uint64_t g_prev_online;

static int g_kmsg_fd = -1;
static int g_boot_state = -1;
static int g_last_mode_seen = -1;

static char g_last_action[96] = "none";
static uint64_t g_last_action_ms;
static unsigned long g_write_ok;
static unsigned long g_write_fail;
static uint64_t g_backoff_until;
static uint64_t g_last_status_ms;
static uint64_t g_status_fail_log_ms;

static void hps_log(const char *fmt, ...)
{
	char msg[768];
	va_list ap;

	va_start(ap, fmt);
	vsnprintf(msg, sizeof(msg), fmt, ap);
	va_end(ap);

	if (g_kmsg_fd >= 0)
		dprintf(g_kmsg_fd, HPS_TAG ": %s\n", msg);
	else
		fprintf(stderr, HPS_TAG ": %s\n", msg);
}

static void log_init(int force_stderr)
{
	if (force_stderr)
		return;
	g_kmsg_fd = open("/dev/kmsg", O_WRONLY | O_CLOEXEC);
}

static uint64_t now_ms(void)
{
	struct timespec ts;

	clock_gettime(CLOCK_MONOTONIC, &ts);
	return (uint64_t)ts.tv_sec * 1000ULL +
	       (uint64_t)ts.tv_nsec / 1000000ULL;
}

static void sleep_ms(int ms)
{
	struct timespec ts;

	if (ms <= 0)
		return;
	ts.tv_sec = ms / 1000;
	ts.tv_nsec = (long)(ms % 1000) * 1000000L;
	while (nanosleep(&ts, &ts) < 0 && errno == EINTR) {
		if (g_stop)
			return;
	}
}

static void on_term(int sig)
{
	(void)sig;
	g_stop = 1;
}

static void on_hup(int sig)
{
	(void)sig;
	g_reload = 1;
}

static int install_signals(void)
{
	struct sigaction sa;

	memset(&sa, 0, sizeof(sa));
	sa.sa_handler = on_term;
	sigemptyset(&sa.sa_mask);
	if (sigaction(SIGTERM, &sa, NULL) || sigaction(SIGINT, &sa, NULL))
		return -1;
	sa.sa_handler = on_hup;
	if (sigaction(SIGHUP, &sa, NULL))
		return -1;
	signal(SIGPIPE, SIG_IGN);
	return 0;
}

static char *trim(char *s)
{
	char *end;

	while (*s && isspace((unsigned char)*s))
		s++;
	end = s + strlen(s);
	while (end > s && isspace((unsigned char)end[-1]))
		*--end = 0;
	return s;
}

static void path_join(char *dst, size_t n, const char *dir, const char *name)
{
	if (dir[0])
		snprintf(dst, n, "%s/%s", dir, name);
	else
		snprintf(dst, n, "%s", name);
}

static void cpu_online_path(const struct hps_ctx *ctx, int cpu,
			    char *buf, size_t n)
{
	snprintf(buf, n, "%s/sys/devices/system/cpu/cpu%d/online",
		 ctx->sys_root, cpu);
}

static void cpu_sys_path(const struct hps_ctx *ctx, const char *leaf,
			 char *buf, size_t n)
{
	snprintf(buf, n, "%s/sys/devices/system/cpu/%s", ctx->sys_root, leaf);
}

static int read_file(const char *path, char *buf, size_t n)
{
	int fd;
	ssize_t r;

	if (n == 0)
		return -1;
	fd = open(path, O_RDONLY | O_CLOEXEC);
	if (fd < 0)
		return -1;
	do {
		r = read(fd, buf, n - 1);
	} while (r < 0 && errno == EINTR);
	close(fd);
	if (r < 0)
		return -1;
	buf[r] = 0;
	return (int)r;
}

static int write_atomic(const char *path, const char *data, size_t len,
			mode_t mode)
{
	char tmp[PATH_MAX];
	int fd;
	ssize_t off = 0;

	if (snprintf(tmp, sizeof(tmp), "%s.tmp.%d", path, (int)getpid()) >=
	    (int)sizeof(tmp))
		return -1;
	fd = open(tmp, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, mode);
	if (fd < 0)
		return -1;
	while (off < (ssize_t)len) {
		ssize_t w = write(fd, data + off, len - (size_t)off);

		if (w < 0) {
			if (errno == EINTR)
				continue;
			close(fd);
			unlink(tmp);
			return -1;
		}
		off += w;
	}
	if (close(fd) < 0) {
		unlink(tmp);
		return -1;
	}
	if (rename(tmp, path) < 0) {
		unlink(tmp);
		return -1;
	}
	return 0;
}

static int ensure_dir(const char *path)
{
	if (mkdir(path, 0770) == 0)
		return 0;
	return errno == EEXIST ? 0 : -1;
}

static int ensure_state_dir(struct hps_ctx *ctx)
{
	if (ensure_dir(ctx->state_dir) == 0)
		return 0;

	if (strcmp(ctx->state_dir, HPS_DEFAULT_STATE_DIR)) {
		hps_log("state dir %s unusable: %s", ctx->state_dir,
			strerror(errno));
		return -1;
	}

	/* SELinux may deny a new directory under /data/misc. */
	const char *fallbacks[] = {
		"/data/local/tmp/nikel-hps",
		"/tmp/nikel-hps",
	};
	size_t i;

	for (i = 0; i < sizeof(fallbacks) / sizeof(fallbacks[0]); i++) {
		if (ensure_dir(fallbacks[i]) == 0) {
			snprintf(ctx->state_dir, sizeof(ctx->state_dir), "%s",
				 fallbacks[i]);
			hps_log("state dir fallback: %s", ctx->state_dir);
			return 0;
		}
	}
	return -1;
}

static void state_path(const struct hps_ctx *ctx, const char *name,
		       char *buf, size_t n)
{
	path_join(buf, n, ctx->state_dir, name);
}

static int parse_cpu_list(const char *s, uint64_t *maskp)
{
	uint64_t mask = 0;
	const char *p = s;

	while (*p) {
		char *end;
		long a, b, i;

		while (*p && (isspace((unsigned char)*p) || *p == ','))
			p++;
		if (!*p)
			break;
		a = strtol(p, &end, 10);
		if (end == p)
			return -1;
		b = a;
		p = end;
		if (*p == '-') {
			p++;
			b = strtol(p, &end, 10);
			if (end == p)
				return -1;
			p = end;
		}
		if (a < 0 || b < 0 || a >= 64 || b >= 64 || b < a)
			return -1;
		for (i = a; i <= b; i++)
			mask |= 1ULL << i;
		if (*p == ',')
			p++;
		else if (*p && !isspace((unsigned char)*p))
			return -1;
	}
	if (!mask)
		return -1;
	*maskp = mask;
	return 0;
}

static int read_present_mask(const struct hps_ctx *ctx, uint64_t *mask)
{
	char path[PATH_MAX], buf[256];

	cpu_sys_path(ctx, "present", path, sizeof(path));
	if (read_file(path, buf, sizeof(buf)) > 0 &&
	    parse_cpu_list(buf, mask) == 0)
		return 0;

	/* Fall back to probing the per-CPU online files. */
	*mask = 1;		/* CPU0 always exists */
	for (int cpu = 1; cpu < HPS_MAX_CPUS; cpu++) {
		cpu_online_path(ctx, cpu, path, sizeof(path));
		if (access(path, F_OK) == 0)
			*mask |= 1ULL << cpu;
	}
	return 0;
}

static int read_online_mask(const struct hps_ctx *ctx, uint64_t present,
			    uint64_t *mask)
{
	char path[PATH_MAX], buf[256];
	int any = 0;

	cpu_sys_path(ctx, "online", path, sizeof(path));
	if (read_file(path, buf, sizeof(buf)) > 0 &&
	    parse_cpu_list(buf, mask) == 0)
		return 0;

	*mask = (present & 1) ? 1 : 0;
	for (int cpu = 1; cpu < HPS_MAX_CPUS; cpu++) {
		if (!(present & (1ULL << cpu)))
			continue;
		cpu_online_path(ctx, cpu, path, sizeof(path));
		if (read_file(path, buf, sizeof(buf)) > 0) {
			if (buf[0] == '1') {
				*mask |= 1ULL << cpu;
				any = 1;
			}
		}
	}
	return any || (*mask & 1) ? 0 : -1;
}

static void format_cpu_list(uint64_t mask, char *buf, size_t n)
{
	size_t off = 0;
	int start = -1, prev = -1;

	buf[0] = 0;
	for (int cpu = 0; cpu <= HPS_MAX_CPUS; cpu++) {
		int set = cpu < HPS_MAX_CPUS && (mask & (1ULL << cpu));

		if (set && start < 0) {
			start = prev = cpu;
			continue;
		}
		if (set) {
			prev = cpu;
			continue;
		}
		if (start >= 0) {
			int w;

			if (start == prev)
				w = snprintf(buf + off, n - off, "%s%d",
					     off ? "," : "", start);
			else
				w = snprintf(buf + off, n - off, "%s%d-%d",
					     off ? "," : "", start, prev);
			if (w > 0 && off + (size_t)w < n)
				off += (size_t)w;
			else
				break;
			start = prev = -1;
		}
	}
}

static int count_bits(uint64_t mask)
{
	int n = 0;

	while (mask) {
		mask &= mask - 1;
		n++;
	}
	return n;
}

static int read_proc_stat(const char *path, struct cpu_sample *cur)
{
	FILE *f;
	char line[512];

	f = fopen(path, "r");
	if (!f)
		return -1;

	for (int i = 0; i < HPS_MAX_CPUS; i++)
		cur[i].valid = 0;

	while (fgets(line, sizeof(line), f)) {
		unsigned long long user, nice, sys, idle, iowait;
		unsigned long long irq, softirq, steal;
		int cpu, n;

		if (strncmp(line, "cpu", 3) ||
		    !isdigit((unsigned char)line[3]))
			continue;
		n = sscanf(line,
			   "cpu%d %llu %llu %llu %llu %llu %llu %llu %llu",
			   &cpu, &user, &nice, &sys, &idle, &iowait,
			   &irq, &softirq, &steal);
		if (n != 9 || cpu < 0 || cpu >= HPS_MAX_CPUS)
			continue;
		cur[cpu].busy = user + nice + sys + irq + softirq + steal;
		cur[cpu].idle = idle + iowait;
		cur[cpu].valid = 1;
	}
	fclose(f);
	return 0;
}

/*
 * Compute A53 and system busy percentages from the delta since the previous
 * call.  Returns -1 only when /proc/stat cannot be read; otherwise the
 * percentages are -1 when there is not enough delta yet.
 */
static int sample_busy_pct(const struct hps_ctx *ctx, uint64_t online,
			   int *a53_pct, int *sys_pct)
{
	struct cpu_sample cur[HPS_MAX_CPUS];
	uint64_t a_busy = 0, a_total = 0;
	uint64_t s_busy = 0, s_total = 0;
	uint64_t prev_online = g_prev_online;

	if (read_proc_stat(ctx->proc_stat, cur) < 0) {
		*a53_pct = *sys_pct = -1;
		return -1;
	}

	for (int cpu = 0; cpu < HPS_MAX_CPUS; cpu++) {
		uint64_t db, di;

		if (!(online & (1ULL << cpu)) || !cur[cpu].valid) {
			g_prev_valid[cpu] = 0;
			continue;
		}
		if (g_prev_valid[cpu] && (prev_online & (1ULL << cpu))) {
			if (cur[cpu].busy >= g_prev[cpu].busy &&
			    cur[cpu].idle >= g_prev[cpu].idle) {
				db = cur[cpu].busy - g_prev[cpu].busy;
				di = cur[cpu].idle - g_prev[cpu].idle;
				if (db + di > 0) {
					s_busy += db;
					s_total += db + di;
					if (cpu < 8) {
						a_busy += db;
						a_total += db + di;
					}
				}
			}
		}
		g_prev[cpu] = cur[cpu];
		g_prev_valid[cpu] = 1;
	}
	g_prev_online = online;

	if (s_total == 0) {
		*a53_pct = *sys_pct = -1;
		return 0;
	}
	*sys_pct = (int)((s_busy * 100 + s_total / 2) / s_total);
	if (a_total == 0)
		*a53_pct = -1;
	else
		*a53_pct = (int)((a_busy * 100 + a_total / 2) / a_total);
	return 0;
}

static void read_loadavg(const struct hps_ctx *ctx, char *buf, size_t n)
{
	char in[256];
	double a = 0.0, b = 0.0, c = 0.0;

	buf[0] = 0;
	if (read_file(ctx->proc_loadavg, in, sizeof(in)) <= 0)
		return;
	if (sscanf(in, "%lf %lf %lf", &a, &b, &c) == 3)
		snprintf(buf, n, "%.2f %.2f %.2f", a, b, c);
}

#ifdef __ANDROID__
static int getprop_boot_completed(void)
{
	int pfd[2];
	pid_t pid;
	char line[32] = { 0 };
	ssize_t n;
	int status;

	if (pipe(pfd) < 0)
		return -1;
	pid = fork();
	if (pid < 0) {
		close(pfd[0]);
		close(pfd[1]);
		return -1;
	}
	if (pid == 0) {
		dup2(pfd[1], STDOUT_FILENO);
		close(pfd[0]);
		close(pfd[1]);
		execl("/system/bin/getprop", "getprop",
		      "sys.boot_completed", (char *)NULL);
		_exit(127);
	}
	close(pfd[1]);
	n = read(pfd[0], line, sizeof(line) - 1);
	close(pfd[0]);
	waitpid(pid, &status, 0);
	if (n <= 0)
		return -1;
	return line[0] == '1';
}
#endif

static int read_boot_completed(void)
{
	const char *env = getenv("HPS_FAKE_BOOT_COMPLETED");

	if (env)
		return atoi(env) != 0;

#ifdef __ANDROID__
	{
		char value[PROP_VALUE_MAX] = { 0 };
		int n = __system_property_get("sys.boot_completed", value);

		if (n > 0)
			return value[0] == '1';
		return getprop_boot_completed();
	}
#else
	return -1;
#endif
}

static int wait_for_boot(const struct hps_ctx *ctx,
			 const struct hps_cfg *cfg)
{
	uint64_t start = now_ms();
	uint64_t last_log = 0;

	if (ctx->no_wait_boot) {
		g_boot_state = 1;
		hps_log("boot wait skipped (--no-wait-boot)");
		return 0;
	}

	hps_log("waiting for sys.boot_completed");
	for (;;) {
		uint64_t elapsed;
		int bc;

		if (g_stop)
			return -1;
		bc = read_boot_completed();
		if (bc == 1) {
			g_boot_state = 1;
			hps_log("sys.boot_completed after %llu ms",
				(unsigned long long)(now_ms() - start));
			return 0;
		}
		if (bc < 0)
			g_boot_state = -1;
		else
			g_boot_state = 0;

		elapsed = now_ms() - start;
		if (bc < 0 && cfg->max_boot_wait_s > 0 &&
		    elapsed >= (uint64_t)cfg->max_boot_wait_s * 1000ULL) {
			hps_log("boot property unreadable after %llu ms, "
				"continuing", (unsigned long long)elapsed);
			g_boot_state = -1;
			return 0;
		}
		if (elapsed - last_log >= 30000) {
			hps_log("still waiting for boot (%llu s, state=%d)",
				(unsigned long long)(elapsed / 1000), bc);
			last_log = elapsed;
		}
		sleep_ms(1000);
	}
}

static void wait_start_delay(const struct hps_cfg *cfg)
{
	uint64_t end = now_ms() + (uint64_t)cfg->start_delay_s * 1000ULL;

	if (!cfg->start_delay_s)
		return;
	hps_log("settling for %d s before touching CPUs",
		cfg->start_delay_s);
	while (!g_stop && now_ms() < end) {
		uint64_t left = end - now_ms();

		sleep_ms(left > 1000 ? 1000 : (int)left);
	}
}

static void cfg_load(const struct hps_ctx *ctx, struct hps_cfg *cfg)
{
	char path[PATH_MAX], buf[8192];
	char *line, *save;

	hps_cfg_defaults(cfg);
	state_path(ctx, "config", path, sizeof(path));
	if (read_file(path, buf, sizeof(buf)) <= 0) {
		hps_cfg_validate(cfg);
		return;
	}

	for (line = strtok_r(buf, "\n", &save); line;
	     line = strtok_r(NULL, "\n", &save)) {
		char *eq, *key, *val, *hash;

		hash = strchr(line, '#');
		if (hash)
			*hash = 0;
		key = trim(line);
		if (!*key)
			continue;
		eq = strchr(key, '=');
		if (!eq)
			continue;
		*eq = 0;
		val = trim(eq + 1);
		key = trim(key);
		for (size_t i = 0; i < sizeof(cfg_keys) / sizeof(cfg_keys[0]);
		     i++) {
			if (!strcmp(key, cfg_keys[i].name)) {
				int *p = (int *)((char *)cfg +
						 cfg_keys[i].offset);
				char *end;

				long v = strtol(val, &end, 0);

				if (end != val && *trim(end) == 0)
					*p = (int)v;
				break;
			}
		}
	}
	hps_cfg_validate(cfg);
}

static int cfg_key_index(const char *key)
{
	for (size_t i = 0; i < sizeof(cfg_keys) / sizeof(cfg_keys[0]); i++) {
		if (!strcmp(key, cfg_keys[i].name))
			return (int)i;
	}
	return -1;
}

static int cfg_write(const struct hps_ctx *ctx, const struct hps_cfg *cfg)
{
	char path[PATH_MAX], buf[4096];
	size_t off = 0;

	state_path(ctx, "config", path, sizeof(path));
	off += (size_t)snprintf(buf + off, sizeof(buf) - off,
		"# nikel-hps configuration (regenerated by `nikel-hps set`)\n"
		"# Changes are picked up within one sample interval; SIGHUP\n"
		"# forces an immediate reload.  See README.md.\n");
	for (size_t i = 0; i < sizeof(cfg_key_names) / sizeof(cfg_key_names[0]);
	     i++) {
		int idx = cfg_key_index(cfg_key_names[i]);
		const int *p = (const int *)((const char *)cfg +
					    cfg_keys[idx].offset);

		if (off >= sizeof(buf))
			break;
		off += (size_t)snprintf(buf + off, sizeof(buf) - off,
					"%s=%d\n", cfg_keys[idx].name, *p);
	}
	return write_atomic(path, buf, strlen(buf), 0644);
}

static int read_mode_file(const struct hps_ctx *ctx, int *mode)
{
	char path[PATH_MAX], buf[64];
	char *s;

	state_path(ctx, "mode", path, sizeof(path));
	if (read_file(path, buf, sizeof(buf)) <= 0)
		return -1;
	s = trim(buf);
	*mode = hps_mode_parse(s);
	return *mode < 0 ? -1 : 0;
}

static int write_mode_file(const struct hps_ctx *ctx, int mode)
{
	char path[PATH_MAX], buf[64];

	state_path(ctx, "mode", path, sizeof(path));
	snprintf(buf, sizeof(buf), "%s\n", hps_mode_name(mode));
	return write_atomic(path, buf, strlen(buf), 0644);
}

static void vendor_config_path(const struct hps_ctx *ctx, char *buf, size_t n)
{
	snprintf(buf, n, "%s/vendor/etc/nikel-hps/nikel-hps.conf",
		 ctx->sys_root);
}

/*
 * Read `mode=...` from a config file.  This key is intentionally not part of
 * struct hps_cfg: the runtime mode lives in the separate `mode` file.  It is
 * used only to seed that file from the vendor default on first boot.
 */
static int read_mode_key_from_file(const char *path, int *mode)
{
	char buf[8192];
	char *line, *save;
	int found = -1;

	if (read_file(path, buf, sizeof(buf)) <= 0)
		return -1;
	for (line = strtok_r(buf, "\n", &save); line;
	     line = strtok_r(NULL, "\n", &save)) {
		char *eq, *key, *val, *hash;

		hash = strchr(line, '#');
		if (hash)
			*hash = 0;
		key = trim(line);
		if (!*key)
			continue;
		eq = strchr(key, '=');
		if (!eq)
			continue;
		*eq = 0;
		val = trim(eq + 1);
		key = trim(key);
		if (!strcmp(key, "mode")) {
			int m = hps_mode_parse(val);

			if (m >= 0) {
				*mode = m;
				found = 0;
			}
			break;
		}
	}
	return found;
}

/*
 * gpu019 installs /vendor/etc/nikel-hps/nikel-hps.conf with
 * `dry_run=1` and `mode=balanced`.  Copy it to the writable state directory
 * only when the runtime config/mode do not exist yet.  An existing
 * /data/misc/nikel-hps/config is always respected, so a user who already ran
 * `nikel-hps set dry_run 0` is not reset by a new boot image.
 */
static void seed_state_from_vendor(struct hps_ctx *ctx)
{
	char cfgpath[PATH_MAX], modepath[PATH_MAX], vpath[PATH_MAX];
	char buf[8192];
	int n, mode = HPS_MODE_BALANCED;

	state_path(ctx, "config", cfgpath, sizeof(cfgpath));
	state_path(ctx, "mode", modepath, sizeof(modepath));
	vendor_config_path(ctx, vpath, sizeof(vpath));

	if (access(cfgpath, F_OK) != 0) {
		n = read_file(vpath, buf, sizeof(buf));
		if (n > 0) {
			if (write_atomic(cfgpath, buf, (size_t)n, 0644) == 0)
				hps_log("seeded config from %s", vpath);
			else
				hps_log("cannot seed config from %s: %s",
					vpath, strerror(errno));
		}
	}

	if (access(modepath, F_OK) != 0) {
		if (read_mode_key_from_file(cfgpath, &mode) < 0)
			read_mode_key_from_file(vpath, &mode);
		if (write_mode_file(ctx, mode) == 0)
			hps_log("seeded mode=%s", hps_mode_name(mode));
		else
			hps_log("cannot seed mode: %s", strerror(errno));
	}
}

static int signal_daemon(const struct hps_ctx *ctx)
{
	char path[PATH_MAX], buf[64], cmdline[256];
	char *end;
	long pid;

	state_path(ctx, "pid", path, sizeof(path));
	if (read_file(path, buf, sizeof(buf)) <= 0)
		return -1;
	pid = strtol(trim(buf), &end, 10);
	if (end == buf || pid <= 1 || pid == (long)getpid())
		return -1;
	/* Do not signal a recycled PID if the pid file is stale. */
	snprintf(path, sizeof(path), "/proc/%ld/cmdline", pid);
	if (read_file(path, cmdline, sizeof(cmdline)) <= 0 ||
	    !strstr(cmdline, "nikel-hps"))
		return -1;
	return kill((pid_t)pid, SIGHUP) == 0 ? 0 : -1;
}

static int a72_is_present(const struct hps_ctx *ctx, uint64_t present)
{
	char path[PATH_MAX];

	if (!(present & HPS_A72_MASK))
		return 0;
	for (int cpu = 8; cpu <= 9; cpu++) {
		if (!(present & (1ULL << cpu)))
			continue;
		cpu_online_path(ctx, cpu, path, sizeof(path));
		if (access(path, F_OK) == 0)
			return 1;
	}
	return 0;
}

static int write_cpu_online(const struct hps_ctx *ctx, int cpu, int on)
{
	char path[PATH_MAX];
	int fd;
	ssize_t n;

	cpu_online_path(ctx, cpu, path, sizeof(path));
	fd = open(path, O_WRONLY | O_CLOEXEC);
	if (fd < 0)
		return -1;
	do {
		n = write(fd, on ? "1" : "0", 1);
	} while (n < 0 && errno == EINTR);
	if (close(fd) < 0 && n == 1)
		return -1;
	return n == 1 ? 0 : -1;
}

static int apply_action(const struct hps_ctx *ctx,
			const struct hps_cfg *cfg, int action,
			uint64_t online_mask, uint64_t now)
{
	int cpu = -1;
	int err;

	if (action == HPS_ACT_ONLINE) {
		for (int n = 8; n <= 9; n++) {
			if (!(online_mask & (1ULL << n))) {
				cpu = n;
				break;
			}
		}
	} else if (action == HPS_ACT_OFFLINE) {
		for (int n = 9; n >= 8; n--) {
			if (online_mask & (1ULL << n)) {
				cpu = n;
				break;
			}
		}
	}

	if (cpu < 0) {
		snprintf(g_last_action, sizeof(g_last_action),
			 "none (no CPU to change)");
		g_last_action_ms = now;
		hps_log("requested %s but no matching A72 is online/offline",
			action == HPS_ACT_ONLINE ? "online" : "offline");
		return -1;
	}

	if (cfg->dry_run) {
		snprintf(g_last_action, sizeof(g_last_action),
			 "would %s cpu%d", action == HPS_ACT_ONLINE ?
			 "online" : "offline", cpu);
		g_last_action_ms = now;
		hps_log("dry-run: would %s cpu%d",
			action == HPS_ACT_ONLINE ? "online" : "offline", cpu);
		return 0;
	}

	err = write_cpu_online(ctx, cpu, action == HPS_ACT_ONLINE);
	if (err == 0) {
		g_write_ok++;
		snprintf(g_last_action, sizeof(g_last_action), "%s cpu%d ok",
			 action == HPS_ACT_ONLINE ? "online" : "offline", cpu);
		g_last_action_ms = now;
		hps_log("%s cpu%d ok",
			action == HPS_ACT_ONLINE ? "online" : "offline", cpu);
		return 0;
	}

	g_write_fail++;
	{
		int saved_errno = errno;

		snprintf(g_last_action, sizeof(g_last_action),
			 "%s cpu%d failed errno=%d",
			 action == HPS_ACT_ONLINE ? "online" : "offline",
			 cpu, saved_errno);
		g_backoff_until = now + HPS_BACKOFF_MS;
		hps_log("%s cpu%d failed: %s (backoff %llu ms)",
			action == HPS_ACT_ONLINE ? "online" : "offline", cpu,
			strerror(saved_errno),
			(unsigned long long)HPS_BACKOFF_MS);
	}
	g_last_action_ms = now;
	return -1;
}

static void status_write(const struct hps_ctx *ctx,
			 const struct hps_cfg *cfg,
			 const struct hps_policy *pol,
			 const struct hps_obs *obs,
			 const struct hps_decision *dec,
			 uint64_t online, uint64_t present,
			 const char *loadavg, uint64_t now)
{
	char path[PATH_MAX], buf[4096], on[64], pres[64];
	size_t off = 0;
	int a53_online, a72_online, cpus_online;

	format_cpu_list(online, on, sizeof(on));
	format_cpu_list(present, pres, sizeof(pres));
	a53_online = count_bits(online & HPS_A53_MASK);
	a72_online = count_bits(online & HPS_A72_MASK);
	cpus_online = count_bits(online);

#define APP(...) do { \
	if (off < sizeof(buf)) \
		off += (size_t)snprintf(buf + off, sizeof(buf) - off, \
					__VA_ARGS__); \
} while (0)

	APP("version=%s\n", HPS_VERSION);
	APP("pid=%d\n", (int)getpid());
	APP("time_ms=%llu\n", (unsigned long long)now);
	APP("state_dir=%s\n", ctx->state_dir);
	APP("sys_root=%s\n", ctx->sys_root[0] ? ctx->sys_root : "/");
	APP("mode=%s\n", hps_mode_name(obs->mode));
	APP("enabled=%d\n", cfg->enabled);
	APP("dry_run=%d\n", cfg->dry_run);
	APP("boot_state=%d\n", g_boot_state);
	APP("present=%s\n", pres);
	APP("online=%s\n", on);
	APP("cpus_online=%d\n", cpus_online);
	APP("a53_online=%d\n", a53_online);
	APP("a72_present=%d\n", obs->a72_present);
	APP("a72_online=%d\n", a72_online);
	APP("a53_busy_pct=%d\n", obs->a53_busy_pct);
	APP("sys_busy_pct=%d\n", obs->sys_busy_pct);
	APP("loadavg=%s\n", loadavg);
	APP("up_pct=%d\n", cfg->up_pct);
	APP("down_pct=%d\n", cfg->down_pct);
	APP("up_samples=%d\n", cfg->up_samples);
	APP("down_samples=%d\n", cfg->down_samples);
	APP("dwell_ms=%d\n", cfg->dwell_ms);
	APP("offline_cooldown_ms=%d\n", cfg->offline_cooldown_ms);
	APP("max_changes_per_min=%d\n", cfg->max_changes_per_min);
	APP("want_a72=%d\n", dec->want_a72);
	APP("reason=%s\n", dec->reason ? dec->reason : "");
	APP("high_count=%d\n", dec->high_count);
	APP("low_count=%d\n", dec->low_count);
	APP("blocked=%d\n", dec->blocked);
	APP("blocked_reason=%s\n", dec->blocked_reason ?
	    dec->blocked_reason : "");
	APP("last_action=%s\n", g_last_action);
	APP("last_action_age_s=%llu\n",
	    g_last_action_ms ? (unsigned long long)
	    ((now - g_last_action_ms) / 1000) : 0);
	APP("actions_total=%lu\n", pol->actions_total);
	APP("write_ok=%lu\n", g_write_ok);
	APP("write_fail=%lu\n", g_write_fail);
	APP("backoff_s=%llu\n",
	    g_backoff_until > now ?
	    (unsigned long long)((g_backoff_until - now + 999) / 1000) : 0);
	APP("start_delay_s=%d\n", cfg->start_delay_s);
#undef APP

	state_path(ctx, "status", path, sizeof(path));
	if (write_atomic(path, buf, strlen(buf), 0644) < 0) {
		if (now - g_status_fail_log_ms >= 60000) {
			hps_log("status write failed: %s", strerror(errno));
			g_status_fail_log_ms = now;
		}
	}
}

static int cmd_once(const struct hps_ctx *ctx, const struct hps_cfg *cfg_in,
		    int mode)
{
	struct hps_cfg cfg = *cfg_in;
	struct hps_policy pol;
	uint64_t present = 0, online = 0;
	char loadavg[64];
	int dummy_a53 = -1, dummy_sys = -1;

	if (ctx->cli_dry_run)
		cfg.dry_run = 1;
	else if (ctx->apply_once)
		/* Explicit --apply is the opt-in for a one-shot CPU write. */
		cfg.dry_run = 0;

	if (read_present_mask(ctx, &present) < 0) {
		fprintf(stderr, "cannot read CPU present mask\n");
		return 1;
	}
	hps_policy_init(&pol, &cfg);

	/* Prime the /proc/stat delta so sample 1 has a real load value. */
	if (read_online_mask(ctx, present, &online) < 0)
		memset(&online, 0, sizeof(online));
	sample_busy_pct(ctx, online, &dummy_a53, &dummy_sys);

	for (int i = 0; i < ctx->once_samples; i++) {
		struct hps_obs obs;
		struct hps_decision dec;
		char online_str[64];
		int a53 = -1, sys = -1;
		uint64_t now;

		sleep_ms(cfg.sample_ms);
		if (read_online_mask(ctx, present, &online) < 0)
			memset(&online, 0, sizeof(online));
		sample_busy_pct(ctx, online, &a53, &sys);
		read_loadavg(ctx, loadavg, sizeof(loadavg));
		format_cpu_list(online, online_str, sizeof(online_str));

		now = now_ms();
		memset(&obs, 0, sizeof(obs));
		obs.now_ms = now;
		obs.mode = mode;
		obs.enabled = cfg.enabled;
		obs.a72_present = a72_is_present(ctx, present);
		obs.a72_online = count_bits(online & HPS_A72_MASK);
		obs.a53_busy_pct = a53;
		obs.sys_busy_pct = sys;
		dec = hps_policy_step(&pol, &obs);

		printf("sample=%d online=%s a53=%d%% sys=%d%% a72=%d "
		       "high=%d/%d low=%d/%d action=%s want=%d "
		       "reason=%s%s%s\n",
		       i + 1, online_str, a53, sys, obs.a72_online,
		       dec.high_count, cfg.up_samples,
		       dec.low_count, cfg.down_samples,
		       dec.action == HPS_ACT_ONLINE ? "online" :
		       dec.action == HPS_ACT_OFFLINE ? "offline" : "none",
		       dec.want_a72, dec.reason ? dec.reason : "",
		       dec.blocked ? " blocked=" : "",
		       dec.blocked ? dec.blocked_reason : "");

		if (dec.action != HPS_ACT_NONE && ctx->apply_once)
			apply_action(ctx, &cfg, dec.action, online, now);
	}
	return 0;
}

static int daemon_run(const struct hps_ctx *ctx)
{
	uint64_t present = 0, online = 0;
	char path[PATH_MAX], loadavg[64];
	int mode = HPS_MODE_BALANCED;
	int lockfd;
	uint64_t next;

	if (ensure_state_dir((struct hps_ctx *)ctx) < 0) {
		hps_log("cannot create state dir");
		return 1;
	}

	seed_state_from_vendor((struct hps_ctx *)ctx);

	state_path(ctx, "lock", path, sizeof(path));
	lockfd = open(path, O_RDWR | O_CREAT | O_CLOEXEC, 0600);
	if (lockfd >= 0 && flock(lockfd, LOCK_EX | LOCK_NB) < 0) {
		hps_log("another instance holds %s", path);
		close(lockfd);
		return 1;
	}

	cfg_load(ctx, &g_cfg);
	if (ctx->cli_dry_run)
		g_cfg.dry_run = 1;
	if (read_mode_file(ctx, &mode) < 0) {
		mode = HPS_MODE_BALANCED;
		write_mode_file(ctx, mode);
	}
	hps_policy_init(&g_policy, &g_cfg);

	read_present_mask(ctx, &present);
	read_online_mask(ctx, present, &online);

	hps_log("start version=%s pid=%d mode=%s state=%s", HPS_VERSION,
		(int)getpid(), hps_mode_name(mode), ctx->state_dir);
	{
		char present_str[64];

		format_cpu_list(present, present_str, sizeof(present_str));
		hps_log("present=%s a72_present=%d dry_run=%d", present_str,
			a72_is_present(ctx, present), g_cfg.dry_run);
	}

	if (wait_for_boot(ctx, &g_cfg) < 0)
		return 0;
	wait_start_delay(&g_cfg);

	hps_log("active mode=%s sample=%dms up=%d%%x%d down=%d%%x%d "
		"dwell=%dms cooldown=%dms",
		hps_mode_name(mode), g_cfg.sample_ms, g_cfg.up_pct,
		g_cfg.up_samples, g_cfg.down_pct, g_cfg.down_samples,
		g_cfg.dwell_ms, g_cfg.offline_cooldown_ms);

	/* Prime the /proc/stat deltas, then let one full sample elapse. */
	{
		int dummy_a53 = -1, dummy_sys = -1;

		sample_busy_pct(ctx, online, &dummy_a53, &dummy_sys);
	}
	sleep_ms(g_cfg.sample_ms);
	next = now_ms();
	while (!g_stop) {
		struct hps_obs obs;
		struct hps_decision dec;
		int a53 = -1, sys = -1;
		uint64_t now;
		int new_mode;

		now = now_ms();

		if (g_reload) {
			g_reload = 0;
			cfg_load(ctx, &g_cfg);
			if (ctx->cli_dry_run)
				g_cfg.dry_run = 1;
			if (read_mode_file(ctx, &new_mode) == 0)
				mode = new_mode;
			hps_policy_config(&g_policy, &g_cfg);
			hps_log("reloaded config mode=%s", hps_mode_name(mode));
		}

		if (read_mode_file(ctx, &new_mode) == 0 && new_mode != mode)
			mode = new_mode;
		if (mode != g_last_mode_seen) {
			hps_log("mode -> %s", hps_mode_name(mode));
			g_last_mode_seen = mode;
		}

		if (read_online_mask(ctx, present, &online) < 0) {
			hps_log("cannot read online mask");
			sleep_ms(g_cfg.sample_ms);
			continue;
		}
		sample_busy_pct(ctx, online, &a53, &sys);
		read_loadavg(ctx, loadavg, sizeof(loadavg));

		memset(&obs, 0, sizeof(obs));
		obs.now_ms = now;
		obs.mode = mode;
		obs.enabled = g_cfg.enabled;
		obs.a72_present = a72_is_present(ctx, present);
		obs.a72_online = count_bits(online & HPS_A72_MASK);
		obs.a53_busy_pct = a53;
		obs.sys_busy_pct = sys;
		dec = hps_policy_step(&g_policy, &obs);

		if (dec.action != HPS_ACT_NONE && now >= g_backoff_until) {
			if (g_cfg.log_actions)
				hps_log("mode=%s a53=%d%% sys=%d%% a72=%d "
					"action=%s reason=%s",
					hps_mode_name(mode), a53, sys,
					obs.a72_online,
					dec.action == HPS_ACT_ONLINE ?
					"online" : "offline",
					dec.reason ? dec.reason : "");
			apply_action(ctx, &g_cfg, dec.action, online, now);
			/* Reflect the new state in the status written below. */
			{
				uint64_t after = online;

				if (read_online_mask(ctx, present, &after) == 0)
					online = after;
			}
			status_write(ctx, &g_cfg, &g_policy, &obs, &dec,
				     online, present, loadavg, now);
			g_last_status_ms = now;
		}

		if (now - g_last_status_ms >=
		    (uint64_t)g_cfg.status_interval_s * 1000ULL) {
			status_write(ctx, &g_cfg, &g_policy, &obs, &dec,
				     online, present, loadavg, now);
			g_last_status_ms = now;
		}

		next += (uint64_t)g_cfg.sample_ms;
		if (next <= now)
			next = now + (uint64_t)g_cfg.sample_ms;
		while (!g_stop && !g_reload) {
			uint64_t t = now_ms();
			uint64_t left;

			if (t >= next)
				break;
			left = next - t;
			sleep_ms(left > 1000 ? 1000 : (int)left);
		}
	}

	hps_log("stop requested, leaving CPU state unchanged");
	if (lockfd >= 0)
		close(lockfd);
	return 0;
}

static int cmd_status(const struct hps_ctx *ctx)
{
	char path[PATH_MAX], buf[8192];

	state_path(ctx, "status", path, sizeof(path));
	if (read_file(path, buf, sizeof(buf)) <= 0) {
		fprintf(stderr, "%s: no status at %s (daemon not started?)\n",
			HPS_TAG, path);
		return 1;
	}
	fputs(buf, stdout);
	return 0;
}

static int cmd_mode(const struct hps_ctx *ctx, const char *name)
{
	int mode = hps_mode_parse(name);

	if (mode < 0) {
		fprintf(stderr, "%s: bad mode '%s' "
			"(powersave|balanced|performance)\n", HPS_TAG, name);
		return 2;
	}
	if (ensure_state_dir((struct hps_ctx *)ctx) < 0) {
		fprintf(stderr, "%s: cannot create %s\n", HPS_TAG,
			ctx->state_dir);
		return 1;
	}
	if (write_mode_file(ctx, mode) < 0) {
		fprintf(stderr, "%s: cannot write mode: %s\n", HPS_TAG,
			strerror(errno));
		return 1;
	}
	signal_daemon(ctx);
	printf("%s\n", hps_mode_name(mode));
	return 0;
}

static int cmd_set(const struct hps_ctx *ctx, const char *key,
		   const char *value)
{
	struct hps_cfg cfg;
	char *end;
	long v;
	int idx;

	idx = cfg_key_index(key);
	if (idx < 0) {
		fprintf(stderr, "%s: unknown key '%s'\n", HPS_TAG, key);
		return 2;
	}
	v = strtol(value, &end, 0);
	if (end == value || *trim(end) != 0) {
		fprintf(stderr, "%s: bad value '%s'\n", HPS_TAG, value);
		return 2;
	}
	if (ensure_state_dir((struct hps_ctx *)ctx) < 0) {
		fprintf(stderr, "%s: cannot create %s\n", HPS_TAG,
			ctx->state_dir);
		return 1;
	}
	cfg_load(ctx, &cfg);
	*(int *)((char *)&cfg + cfg_keys[idx].offset) = (int)v;
	hps_cfg_validate(&cfg);
	if (cfg_write(ctx, &cfg) < 0) {
		fprintf(stderr, "%s: cannot write config: %s\n", HPS_TAG,
			strerror(errno));
		return 1;
	}
	signal_daemon(ctx);
	printf("%s=%d\n", cfg_keys[idx].name,
	       *(int *)((char *)&cfg + cfg_keys[idx].offset));
	return 0;
}

static int cmd_show_config(const struct hps_ctx *ctx)
{
	struct hps_cfg cfg;

	cfg_load(ctx, &cfg);
	for (size_t i = 0; i < sizeof(cfg_key_names) / sizeof(cfg_key_names[0]);
	     i++) {
		int idx = cfg_key_index(cfg_key_names[i]);

		printf("%s=%d\n", cfg_keys[idx].name,
		       *(int *)((char *)&cfg + cfg_keys[idx].offset));
	}
	return 0;
}

static void usage(FILE *out)
{
	fprintf(out,
"usage: nikel-hps [command] [options]\n"
"\n"
"commands:\n"
"  daemon                 run the hotplug daemon (default)\n"
"  once [--samples N] [--apply]\n"
"                         take N samples, print the decision; only\n"
"                         --apply changes CPU state\n"
"  status                 print the daemon's status file\n"
"  mode <m>               set powersave|balanced|performance\n"
"  set <key> <value>      change a tunable in the config file\n"
"  show-config            print the effective config\n"
"\n"
"options:\n"
"  --state-dir DIR        default " HPS_DEFAULT_STATE_DIR "\n"
"  --sys-root DIR         prefix for /sys (host tests)\n"
"  --proc-stat FILE       default /proc/stat\n"
"  --proc-loadavg FILE    default /proc/loadavg\n"
"  --dry-run              log decisions without writing CPU state\n"
"  --no-wait-boot         do not wait for sys.boot_completed\n"
"  --log-stderr           log to stderr instead of /dev/kmsg\n"
"  -h, --help             this text\n");
}

static int parse_opts(struct hps_ctx *ctx, int argc, char **argv,
		      const char **cmd, char **cmd_args, int *nargs)
{
	int i;

	*cmd = NULL;
	*nargs = 0;
	for (i = 1; i < argc; i++) {
		char *a = argv[i];

		if (!strcmp(a, "--state-dir") && i + 1 < argc) {
			snprintf(ctx->state_dir, sizeof(ctx->state_dir), "%s",
				 argv[++i]);
		} else if (!strcmp(a, "--sys-root") && i + 1 < argc) {
			snprintf(ctx->sys_root, sizeof(ctx->sys_root), "%s",
				 argv[++i]);
		} else if (!strcmp(a, "--proc-stat") && i + 1 < argc) {
			snprintf(ctx->proc_stat, sizeof(ctx->proc_stat), "%s",
				 argv[++i]);
		} else if (!strcmp(a, "--proc-loadavg") && i + 1 < argc) {
			snprintf(ctx->proc_loadavg,
				 sizeof(ctx->proc_loadavg), "%s",
				 argv[++i]);
		} else if (!strcmp(a, "--dry-run")) {
			ctx->cli_dry_run = 1;
		} else if (!strcmp(a, "--no-wait-boot")) {
			ctx->no_wait_boot = 1;
		} else if (!strcmp(a, "--log-stderr")) {
			ctx->log_stderr = 1;
		} else if (!strcmp(a, "--apply")) {
			ctx->apply_once = 1;
		} else if (!strcmp(a, "--samples") && i + 1 < argc) {
			ctx->once_samples = atoi(argv[++i]);
			if (ctx->once_samples < 1)
				ctx->once_samples = 1;
			if (ctx->once_samples > 1000)
				ctx->once_samples = 1000;
		} else if (!strcmp(a, "-h") || !strcmp(a, "--help")) {
			usage(stdout);
			return 1;
		} else if (!*cmd &&
			   (!strcmp(a, "daemon") || !strcmp(a, "once") ||
			    !strcmp(a, "status") || !strcmp(a, "mode") ||
			    !strcmp(a, "set") ||
			    !strcmp(a, "show-config"))) {
			*cmd = a;
		} else if (a[0] == '-') {
			fprintf(stderr, "%s: unknown option '%s'\n", HPS_TAG, a);
			return -1;
		} else {
			if (*nargs >= 4) {
				fprintf(stderr, "%s: too many arguments\n",
					HPS_TAG);
				return -1;
			}
			cmd_args[(*nargs)++] = a;
		}
	}
	return 0;
}

int main(int argc, char **argv)
{
	const char *cmd = NULL;
	char *args[4];
	int nargs = 0;
	int rc;

	memset(&g_ctx, 0, sizeof(g_ctx));
	snprintf(g_ctx.state_dir, sizeof(g_ctx.state_dir), "%s",
		 HPS_DEFAULT_STATE_DIR);
	snprintf(g_ctx.proc_stat, sizeof(g_ctx.proc_stat), "/proc/stat");
	snprintf(g_ctx.proc_loadavg, sizeof(g_ctx.proc_loadavg),
		 "/proc/loadavg");
	g_ctx.once_samples = 1;

	rc = parse_opts(&g_ctx, argc, argv, &cmd, args, &nargs);
	if (rc != 0)
		return rc > 0 ? 0 : 2;
	if (!cmd)
		cmd = "daemon";

	g_cfg.enabled = 1;
	hps_cfg_defaults(&g_cfg);
	install_signals();

	if (!strcmp(cmd, "status"))
		return cmd_status(&g_ctx);

	if (!strcmp(cmd, "mode")) {
		if (nargs != 1) {
			fprintf(stderr, "%s: mode needs one argument\n",
				HPS_TAG);
			return 2;
		}
		log_init(1);
		return cmd_mode(&g_ctx, args[0]);
	}

	if (!strcmp(cmd, "set")) {
		if (nargs != 2) {
			fprintf(stderr, "%s: set needs key and value\n",
				HPS_TAG);
			return 2;
		}
		log_init(1);
		return cmd_set(&g_ctx, args[0], args[1]);
	}

	if (!strcmp(cmd, "show-config")) {
		return cmd_show_config(&g_ctx);
	}

	if (!strcmp(cmd, "once")) {
		int mode = HPS_MODE_BALANCED;

		cfg_load(&g_ctx, &g_cfg);
		if (read_mode_file(&g_ctx, &mode) < 0)
			mode = HPS_MODE_BALANCED;
		log_init(1);	/* once is interactive; keep stdout clean */
		return cmd_once(&g_ctx, &g_cfg, mode);
	}

	/* daemon */
	log_init(g_ctx.log_stderr);
	return daemon_run(&g_ctx);
}
