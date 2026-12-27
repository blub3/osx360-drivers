/*
 * sccost: the time of an ordinary system call, for QD4 of docs/ALTIVEC-TO-DEFAULT.md section 10.
 *
 * With the AltiVec feature set, every exception through xnu's xcpCommon saves and sets VRSAVE and VSCR
 * (osfmk/ppc/lowmem_vectors.s of xnu-792.24.17, :2048-2064 in, :3455-3465 out); on l3t that is skipped.
 * This times getppid by syscall() (an ordinary system call, not a fast trap), R runs of N calls, with
 * mach_absolute_time (the commpage, no system call), and prints nanoseconds per call and the median.
 * It has no vector words (the Makefile checks), so it runs alike on l3t, l3q and the G5.
 *
 * Output: "I" lines (what ran where), "R" lines (one run), one "M" line (the median of the runs).
 * Usage: sccost [-n CALLS] [-r RUNS]   (default 1000000 and 3; RUNS at most 15)
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/sysctl.h>
#include <sys/syscall.h>
#include <mach/mach_time.h>

#define MAXRUNS 15

static int get_int(const char *name)
{
	int v = -1;
	size_t len = sizeof(v);

	if (sysctlbyname(name, &v, &len, NULL, 0) != 0)
		return -1;
	return v;
}

static int cmp_double(const void *a, const void *b)
{
	double x = *(const double *)a, y = *(const double *)b;

	return (x > y) - (x < y);
}

int main(int argc, char **argv)
{
	long calls = 1000000, i;
	int runs = 3, k, c;
	mach_timebase_info_data_t tb;
	double ns[MAXRUNS], sorted[MAXRUNS];
	pid_t parent;

	while ((c = getopt(argc, argv, "n:r:")) != -1) {
		switch (c) {
		case 'n': calls = strtol(optarg, NULL, 10); break;
		case 'r': runs = (int)strtol(optarg, NULL, 10); break;
		default:
			fprintf(stderr, "usage: sccost [-n CALLS] [-r RUNS]\n");
			return 1;
		}
	}
	if (calls < 1 || runs < 1 || runs > MAXRUNS) {
		fprintf(stderr, "sccost: CALLS must be at least 1, RUNS 1 to %d\n", MAXRUNS);
		return 1;
	}
	if (mach_timebase_info(&tb) != 0 || tb.denom == 0) {
		fprintf(stderr, "sccost: no timebase\n");
		return 1;
	}

	printf("I\tsccost\t1\n");
	printf("I\ttimebase\t%u/%u\n", tb.numer, tb.denom);
	printf("I\thw.vectorunit\t%d\n", get_int("hw.vectorunit"));
	printf("I\thw.ncpu\t%d\n", get_int("hw.ncpu"));
	printf("I\thw.cpusubtype\t%d\n", get_int("hw.cpusubtype"));
	printf("I\tcalls\t%ld\n", calls);
	printf("I\truns\t%d\n", runs);
	fflush(stdout);

	parent = getppid();
	for (k = 0; k < runs; k++) {
		uint64_t t0, t1;

		t0 = mach_absolute_time();
		for (i = 0; i < calls; i++) {
			if (syscall(SYS_getppid) != parent) {
				fprintf(stderr, "sccost: getppid changed in run %d\n", k + 1);
				return 2;
			}
		}
		t1 = mach_absolute_time();
		ns[k] = (double)(t1 - t0) * (double)tb.numer / (double)tb.denom / (double)calls;
		printf("R\t%d\t%.1f\n", k + 1, ns[k]);
		fflush(stdout);
	}

	memcpy(sorted, ns, sizeof(double) * (size_t)runs);
	qsort(sorted, (size_t)runs, sizeof(double), cmp_double);
	if (runs % 2)
		printf("M\tmedian\t%.1f\n", sorted[runs / 2]);
	else
		printf("M\tmedian\t%.1f\n", (sorted[runs / 2 - 1] + sorted[runs / 2]) / 2.0);
	return 0;
}
