/*
 * Benchmarking framework for memory allocators
 * Uses tdigest for accurate latency percentile tracking
 */

#ifndef BENCH_FRAMEWORK_H
#define BENCH_FRAMEWORK_H

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include <time.h>
#include <pthread.h>

/* Forward declaration of tdigest */
typedef struct td_histogram td_histogram_t;

/* CPU usage from getrusage */
typedef struct bench_cpu_usage {
    double user_ms;
    double sys_ms;
} bench_cpu_usage_t;

/* Allocator function pointers for testing different implementations */
typedef struct allocator_ops {
    const char *name;
    void* (*alloc)(size_t);
    void* (*calloc)(size_t, size_t);
    void* (*realloc)(void*, size_t);
    void (*free)(void*);
    /* Optional size-carrying free, for the callers that already know the
     * size they asked alloc() for (prodcons: the ring carries it).  When set,
     * such a caller uses it INSTEAD of free() so the allocator need not
     * recover the size from an in-band header -- for umem's API arm that
     * header read is a cross-core coherence miss on a line the producer wrote
     * (r8rss O5).  NULL => the caller must use free() (single/multi/frag, and
     * every allocator whose free() is already sizeless: libc, jemalloc, ...).
     * The size passed is the SAME value passed to alloc(). */
    void (*free_sized)(void *ptr, size_t alloc_size);
    void (*cleanup)(void);  /* Optional cleanup between runs */
} allocator_ops_t;

/* Benchmark result statistics */
typedef struct bench_stats {
    const char *allocator_name;
    const char *workload_name;

    /* Throughput */
    uint64_t total_operations;
    double elapsed_seconds;
    double ops_per_second;
    /* Latency (nanoseconds) */
    double latency_p50;
    double latency_p90;
    double latency_p99;
    double latency_p999;
    double latency_min;
    double latency_max;
    double latency_mean;
    /* Latency is sampled: each worker times one operation in
     * lat_sample_every (its own counter), so the percentiles above are
     * estimates from latency_samples timed operations, not from every one.
     * Throughput (total_operations) still counts every operation. */
    uint32_t lat_sample_every;
    uint64_t latency_samples;

    /* Memory.
     *
     * peak_rss_bytes is the RSS observed at the live-set peak DURING the run
     * for the workloads that sample it (fragmentation), not the RSS left over
     * after cleanup -- reading it after the final free reported a
     * post-teardown number and called it a peak.
     *
     * live_bytes_at_peak is the simultaneously-live allocated byte count at
     * that same instant.  fragmentation_ratio is peak_rss_bytes /
     * live_bytes_at_peak, i.e. a ratio of two quantities measured at the SAME
     * instant.  It is only defined for workloads that hold a live set; see
     * has_fragmentation.
     *
     * The reported sample is the one at the LIVE-SET PEAK -- the largest live
     * byte count seen, with the RSS observed at that instant -- and NOT the
     * sample with the worst ratio.  Maximising the ratio finds the sample with
     * the smallest denominator, not the most overhead: RSS is near-monotonic
     * (freeing rarely returns it), so at high thread counts a momentary dip in
     * aggregate live bytes yields an enormous ratio that says nothing about
     * the allocator.  Measured at 192 threads that rule reported 505 while the
     * implied RSS stayed flat at ~1.1GB across every thread count.
     * max_rss_bytes carries the largest RSS seen at any sample, for reference.
     *
     * has_fragmentation = 0 means this workload does not define a
     * fragmentation number and none is reported.  The allocate-and-
     * immediately-free workloads (single/multi/prodcons) never hold a
     * meaningful live set, and dividing RSS by CUMULATIVE allocation
     * traffic -- which is what they used to do -- yields a figure that
     * tends to zero the longer you run, so it is not reported at all. */
    size_t peak_rss_bytes;        /* RSS at the live-set peak, where sampled */
    size_t current_rss_bytes;
    size_t bytes_allocated;       /* cumulative traffic, not live bytes */
    size_t bytes_freed;
    size_t live_bytes_at_peak;    /* live bytes when peak_rss was sampled */
    size_t peak_live_bytes;       /* max simultaneously-live bytes */
    size_t max_rss_bytes;         /* VmHWM: process RSS high-water mark */
    /* The live series is a MOVING quantity (threads desynchronise at high
     * counts, so some free while others allocate).  These summarise it so a
     * single noisy sample cannot become the headline number:
     *   frag_live_median   median of the sampled live-byte series
     *   frag_ratio_median  median of the sampled rss/live series
     *   frag_samples       how many samples that summary rests on
     * has_fragmentation requires at least 8 samples: fewer is a single-sample
     * observation, and calling it a distribution would repeat the mistake. */
    size_t frag_live_median;
    double frag_ratio_median;
    size_t frag_samples;
    /* Allocation failures during the run.  A failed allocation is NOT an
     * operation, so a run that hit them completed LESS WORK than requested --
     * which silently makes its throughput incomparable to a run that did not.
     * Reported as a column, never only as a stderr warning: the sustained
     * 192-thread run had umem complete 16M operations against libc's 36.5M
     * from the same -n, and nothing in the output said why. */
    uint64_t alloc_failures;
    double fragmentation_ratio;   /* peak RSS / live bytes at that instant */
    int has_fragmentation;        /* 0 => undefined for this workload */

    /* Thread count (for multithreaded tests).  This is the number of threads
     * that actually ran the workload, not the number requested: a 1-thread
     * workload asked for 192 threads must report 1. */
    int thread_count;

    /* CPU overhead */
    bench_cpu_usage_t cpu_usage;

        /* Stability across repeated runs (set by bench_run_n).
     * ops_cov = stddev/mean of ops_per_second over the measured runs.
     * runs_measured = number of runs kept (warm-up runs excluded).
     * unstable = 1 if ops_cov > BENCH_UNSTABLE_COV (do not gate on it).
     * ops_floor_raised = 1 if the requested per-thread budget was below
     * BENCH_MIN_OPS_PER_THREAD and was raised to it, so the reported total
     * is larger than the one asked for. */
    double ops_cov;
    int runs_measured;
    int unstable;
    int ops_floor_raised;
} bench_stats_t;

/* Workload function signature */
typedef void (*workload_fn)(allocator_ops_t *ops, bench_stats_t *stats, void *config);

/* A run set with CoV above this fraction is flagged unstable. */
#define BENCH_UNSTABLE_COV 0.10

/*
 * Minimum work per thread.  A point that runs for microseconds measures
 * scheduling noise, not the allocator: the 192-thread multi points published
 * before 2026-09-22 measured ~52k total operations in ~3.8ms with >27% CoV
 * because the operation budget was divided by the thread count twice (once in
 * matrix.sh, once again in bench_main.c).  bench_run refuses to run a point
 * below this floor and raises it instead, recording that it did so.
 */
#define BENCH_MIN_OPS_PER_THREAD 100000

/* Workload configuration.
 *
 * operation_count is TOTAL operations for the whole workload, across all
 * threads -- never per-thread.  Each workload divides by its own thread
 * count internally.  Callers must NOT pre-divide (that was the P2.1 double
 * division).  bench_main's -n option and matrix.sh's -n option are both
 * total-ops for the same reason. */
typedef struct workload_config {
    const char *name;
    workload_fn fn;
    int thread_count;
    uint64_t operation_count;   /* TOTAL across all threads */
    size_t min_size;
    size_t max_size;
    void *custom_data;
    /* Interval mode (bench_main -D SEC:COUNT), prodcons and frag only.
     * intervals > 0: run ONE process for `intervals` consecutive
     * `interval_sec`-second intervals, terminated by time, not by
     * operation_count, and write each interval's own stats to
     * interval_out[0..intervals-1] (caller-owned).  A long run's warm-up is
     * then discarded from the SAME process's samples; separate short
     * processes warm the OS but never the allocator under test.
     * frag's live pool is sized from frag_live_mib instead (below), so the
     * live set is chosen explicitly, not by how fast the box is. */
    int intervals;
    double interval_sec;
    /* Interval-mode frag only: target PEAK live set in MiB, total across
     * threads (0 => BENCH_FRAG_LIVE_MIB_DEFAULT).  Each worker's pool holds
     * frag_live_mib / threads / mean((min_size, max_size)) objects.  It used
     * to be operation_count / threads / 4 with the 100k-op per-thread floor,
     * i.e. >= 25k objects per thread: ~196 GB live at 16-64 KB and t=192. */
    size_t frag_live_mib;
    /* Time 1 operation in N per worker (bench_main -T N, default
     * BENCH_LAT_SAMPLE_DEFAULT).  0 or 1 => time every operation.  Two
     * clock_gettime calls and a t-digest insert per op were 46 % + 30 % of
     * jemalloc frag at t=192 and squeezed allocator ratios toward 1. */
    uint32_t lat_sample_every;
    struct bench_stats *interval_out;
    /* Optional: called by the driver thread as each interval completes, with
     * that interval's filled stats and index, so a long run's rows are out
     * (and survive a later crash) before the run ends. */
    void (*interval_done)(const struct bench_stats *st, int k);
} workload_config_t;

#define BENCH_FRAG_LIVE_MIB_DEFAULT 1024
#define BENCH_LAT_SAMPLE_DEFAULT 16

/* Test hook: size and alignment of the multi, prodcons and frag per-worker
 * context types (each must be one or more whole cache lines). */
void bench_ctx_layout(size_t sz[3], size_t al[3]);

/* Per-thread share of the total budget, never below the work floor.
 * Returns the per-thread count and, if raised is non-NULL, whether the floor
 * had to be applied (so the caller can report an honest total). */
static inline uint64_t bench_ops_per_thread(uint64_t total_ops, int nthreads,
                                            int *raised) {
    if (nthreads < 1) nthreads = 1;
    uint64_t per = total_ops / (uint64_t)nthreads;
    if (per < BENCH_MIN_OPS_PER_THREAD) {
        if (raised) *raised = 1;
        per = BENCH_MIN_OPS_PER_THREAD;
    } else if (raised) {
        *raised = 0;
    }
    return per;
}

/*
 * Time measurement helpers.  macOS's CLOCK_MONOTONIC ticks in microseconds,
 * so 92 % of timed mallocs there read 0 ns and every latency quantile was 0;
 * its CLOCK_MONOTONIC_RAW resolves 42 ns (M1 Ultra, macOS 26.7).
 */
#if defined(__APPLE__)
#define BENCH_CLOCK CLOCK_MONOTONIC_RAW
#else
#define BENCH_CLOCK CLOCK_MONOTONIC
#endif
static inline uint64_t bench_get_ns(void) {
    struct timespec ts;
    clock_gettime(BENCH_CLOCK, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ULL + (uint64_t)ts.tv_nsec;
}

/* Memory measurement */
size_t bench_get_rss_bytes(void);

/* Read VmRSS from /proc/self/status (Linux only, returns bytes) */
size_t bench_get_vmrss_bytes(void);

/* Read VmHWM (RSS high-water mark) from /proc/self/status, in bytes.
 * Reported alongside the fragmentation pair: RSS is near-monotonic, so the
 * ratio's numerator carries history its denominator does not, and a reader
 * needs the high-water mark to tell real overhead from inherited RSS. */
size_t bench_get_vmhwm_bytes(void);

/* CPU usage measurement */
bench_cpu_usage_t bench_get_cpu_usage(void);

/* Run a single benchmark (one run, no warm-up discard). */
int bench_run(allocator_ops_t *ops, workload_config_t *workload, bench_stats_t *stats);

/* Run a benchmark warmups+runs times: discard the warm-up runs, keep the
 * median (by ops_per_second) run's full stats, and fill ops_cov/runs_measured/
 * unstable across the kept runs. runs<=1 && warmups<=0 behaves like bench_run. */
int bench_run_n(allocator_ops_t *ops, workload_config_t *workload,
                bench_stats_t *stats, int warmups, int runs);

/* Print results in human-readable format */
void bench_print_stats(const bench_stats_t *stats);

/* Print results in CSV format for analysis */
void bench_print_csv_header(void);
void bench_print_csv_row(const bench_stats_t *stats);

/* Historical tracking: append result to TOML file */
int bench_append_history(const bench_stats_t *stats, const char *history_path);

/* Compare against historical results, return 1 if regression detected */
int bench_compare_history(const bench_stats_t *stats,
                          const char *history_path);

/* Standard workloads */
void workload_single_thread(allocator_ops_t *ops, bench_stats_t *stats, void *config);
void workload_multi_thread(allocator_ops_t *ops, bench_stats_t *stats, void *config);
void workload_producer_consumer(allocator_ops_t *ops, bench_stats_t *stats, void *config);
void workload_fragmentation(allocator_ops_t *ops, bench_stats_t *stats, void *config);

/* Allocator implementations.  Every one but libc/umem is loaded via
 * dlopen(RTLD_LOCAL) in allocators.c's constructors; .alloc == NULL means
 * the library wasn't found at runtime (bench_main skips it, matrix.sh's
 * probe_alloc() detects it) -- there is no compile-time HAVE_* gate. */
extern allocator_ops_t allocator_libc;
extern allocator_ops_t allocator_umem;
/* umem through libumem_malloc.so's malloc()/free(); non-NULL only when that
 * library is LD_PRELOADed.  Distinct from allocator_umem (API + 16-byte
 * wrapper header) and labelled separately in every result. */
extern allocator_ops_t allocator_umem_preload;
extern allocator_ops_t allocator_jemalloc;
extern allocator_ops_t allocator_tcmalloc;
extern allocator_ops_t allocator_mimalloc;
extern allocator_ops_t allocator_snmalloc;
extern allocator_ops_t allocator_scudo;
extern allocator_ops_t allocator_rpmalloc;

#endif /* BENCH_FRAMEWORK_H */
