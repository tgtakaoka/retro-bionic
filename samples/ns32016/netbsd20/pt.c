/* pt.c: what a port of the virtual memory system and the traps can get wrong */
#include <sys/types.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <errno.h>
#include <fcntl.h>
#include <setjmp.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int fails;
#define CHECK(c) do { if (!(c)) { fails++; printf("FAIL %s:%d %s (errno %d)\n", __func__, __LINE__, #c, errno); } } while (0)
static sigjmp_buf env; static volatile int got; static void * volatile addr;
static void onsig(int s, siginfo_t *i, void *u) { got = s; addr = i ? i->si_addr : 0; siglongjmp(env, 1); }
static void catch(int s) { struct sigaction a; memset(&a, 0, sizeof a); a.sa_sigaction = onsig; a.sa_flags = SA_SIGINFO; sigaction(s, &a, 0); }
static int fault(int s, volatile char *p, int w) { got = 0; if (sigsetjmp(env, 1) == 0) { if (w) *p = 1; else (void)*p; } return got == s; }
static int reap(void) { int st; if (wait(&st) < 0) return -1; return st; }

static void bad_pointers(void) {
	static char *bad[] = { (char *)0, (char *)4, (char *)0xfff000, (char *)0xfffc00, (char *)0xfffffe, (char *)0x1000000, (char *)0x1002000, (char *)0x7ffffff0, (char *)0xfffffff0 };
	char b[64]; int f = open("/etc/hosts", O_RDONLY), n = open("/dev/null", O_WRONLY), p[2], i; struct stat st;
	pipe(p); write(p[1], "0123456789", 10);
	for (i = 0; i < 9; i++) {
		errno = 0; if (read(f, bad[i], 8) != -1 || errno != EFAULT) { fails++; printf("FAIL read %p errno %d\n", bad[i], errno); }
		errno = 0; if (write(p[1], bad[i], 8) != -1 || errno != EFAULT) { fails++; printf("FAIL write %p errno %d\n", bad[i], errno); }
		errno = 0; if (open(bad[i], O_RDONLY) != -1 || errno != EFAULT) { fails++; printf("FAIL open %p errno %d\n", bad[i], errno); }
		errno = 0; if (stat("/etc/hosts", (struct stat *)bad[i]) != -1 || errno != EFAULT) { fails++; printf("FAIL stat %p errno %d\n", bad[i], errno); }
	}
	errno = 0; CHECK(read(f, (char *)0x2000, 8) == -1 && errno == EFAULT); /* text is read-only */
	CHECK(stat("/etc/hosts", &st) == 0); close(f); close(n); close(p[0]); close(p[1]); (void)b;
}
static void faults(void) {
	char *m = mmap(0, 8192, PROT_READ | PROT_WRITE, MAP_ANON | MAP_PRIVATE, -1, 0);
	catch(SIGSEGV); catch(SIGBUS); CHECK(m != MAP_FAILED);
	CHECK(fault(SIGSEGV, (char *)0x10, 0) && addr == (void *)0x10); CHECK(fault(SIGSEGV, (char *)0xfffc00, 1));
	m[4096] = 5; CHECK(mprotect(m + 4096, 4096, PROT_READ) == 0); CHECK(m[4096] == 5); CHECK(fault(SIGSEGV, m + 4096, 1) || got == SIGBUS); CHECK(m[4096] == 5);
	CHECK(mprotect(m + 4096, 4096, PROT_READ | PROT_WRITE) == 0); m[4096] = 6; CHECK(m[4096] == 6);
	CHECK(munmap(m + 4096, 4096) == 0); CHECK(fault(SIGSEGV, m + 4096, 0)); munmap(m, 4096);
	signal(SIGSEGV, SIG_DFL); signal(SIGBUS, SIG_DFL);
}
static void traps(void) {
	volatile int z = 0, r; int i; static const int s[] = { SIGTRAP, SIGILL };
	catch(SIGFPE); catch(SIGTRAP); catch(SIGILL);
	got = 0; if (sigsetjmp(env, 1) == 0) r = 1 / z; CHECK(got == SIGFPE);
	got = 0; if (sigsetjmp(env, 1) == 0) __asm("bpt"); CHECK(got == s[0]);
	got = 0; if (sigsetjmp(env, 1) == 0) __asm(".byte 0xff,0xff,0xff"); CHECK(got == s[1]);
	got = 0; if (sigsetjmp(env, 1) == 0) __asm("bicpsrw 0x100"); CHECK(got == SIGILL || got == SIGBUS);
	for (i = 0; i < 3; i++) __asm("flag");
	signal(SIGFPE, SIG_DFL); signal(SIGTRAP, SIG_DFL); signal(SIGILL, SIG_DFL);
}
static void cow(void) {
	enum { N = 300000 }; int *a = malloc(N * 4), i, k, bad = 0; pid_t p;
	for (i = 0; i < N; i++) a[i] = i;
	for (k = 1; k <= 3; k++) if ((p = fork()) == 0) {
		for (i = 0; i < N; i++) if (a[i] != i) _exit(1);
		for (i = 0; i < N; i++) a[i] = i * k; sleep(1);
		for (i = 0; i < N; i++) if (a[i] != i * k) _exit(2);
		_exit(0);
	} else CHECK(p > 0);
	for (k = 0; k < 3; k++) CHECK(reap() == 0);
	for (i = 0; i < N; i++) bad += a[i] != i; CHECK(bad == 0); free(a);
}
static void files(void) {
	enum { L = 200000 }; int f = open("/tmp/pt.dat", O_RDWR | O_CREAT | O_TRUNC, 0600), i, bad = 0; unsigned char *m, *b = malloc(L);
	for (i = 0; i < L; i++) b[i] = i * 7 + (i >> 8);
	CHECK(write(f, b, L) == L);
	m = mmap(0, L, PROT_READ | PROT_WRITE, MAP_SHARED, f, 0); CHECK(m != MAP_FAILED);
	for (i = 0; i < L; i++) bad += m[i] != b[i]; CHECK(bad == 0);
	for (i = 0; i < L; i += 1000) m[i] = b[i] = i / 1000; msync(m, L, MS_SYNC); munmap(m, L);
	lseek(f, 0, 0); memset(b, 0, 10); m = malloc(L); CHECK(read(f, m, L) == L);
	for (i = 0, bad = 0; i < L; i++) bad += m[i] != (i % 1000 ? (unsigned char)(i * 7 + (i >> 8)) : (unsigned char)(i / 1000)); CHECK(bad == 0);
	close(f); unlink("/tmp/pt.dat"); free(b); free(m);
}
static int deep(int n) { volatile char b[1000]; b[0] = n; b[999] = n + 1; if (n == 0) return 0; return deep(n - 1) + (b[0] == (char)n && b[999] == (char)(n + 1) ? 1 : 0); }
static volatile int ticks; static volatile double tickd;
static void tick(int s) { tickd = tickd * 1.5 + 0.25; if (tickd > 1e6) tickd = 1; ticks++; }
/* A line now and then from a test that takes minutes on the board */
static void progress(int done, int all) { printf("%d/%d\n", done, all); }
static void timers(void) {	/* registers and the FPU must survive signals */
	struct itimerval t = { { 0, 20000 }, { 0, 20000 } }; int i, j, bad = 0; register int a = 11, b = 22, c = 33; double x, want = 0;
	struct timeval t0, t1; int ms;
	for (j = 1; j <= 2000; j++) want += 1.0 / j;
	gettimeofday(&t0, 0); signal(SIGALRM, tick); setitimer(ITIMER_REAL, &t, 0);
	for (i = 0; i < 40; i++) { for (x = 0, j = 1; j <= 2000; j++) { x += 1.0 / j; a ^= j; b += a; c ^= b; b -= a; a ^= j; c ^= b + (a ^ j); if (a != 11 || b != 22) bad++; } bad += x != want; if ((i + 1) % 10 == 0) progress((i + 1) / 10, 4); }
	memset(&t, 0, sizeof t); setitimer(ITIMER_REAL, &t, 0); gettimeofday(&t1, 0);
	ms = (t1.tv_sec - t0.tv_sec) * 1000 + (t1.tv_usec - t0.tv_usec) / 1000; printf("(%d signals in %d ms) ", ticks, ms);
	CHECK(bad == 0); CHECK(ticks > 3 && ticks >= ms / 60 && ticks <= ms / 15);
}
static void fpu(void) {		/* four processes with different FPU contents */
	int k; pid_t p;
	for (k = 1; k <= 4; k++) if ((p = fork()) == 0) {
		int i, j; double x = 0, y;
		for (i = 1; i <= 3000; i++) x += (double)k / i;
		for (j = 0; j < 12; j++) { for (y = 0, i = 1; i <= 3000; i++) y += (double)k / i; if (y != x) _exit(1); if (k == 1 && (j + 1) % 3 == 0) progress((j + 1) / 3, 4); }
		_exit(0);
	}
	for (k = 1; k <= 4; k++) CHECK(reap() == 0);
}
static void pipes(void) {
	int p[2], i; unsigned char b[3000]; unsigned sum = 0, n, t = 0; pipe(p);
	if (fork() == 0) { close(p[0]); for (i = 0; i < 100; i++) { memset(b, i, sizeof b); write(p[1], b, sizeof b); } _exit(0); }
	close(p[1]); while ((int)(n = read(p[0], b, 1777)) > 0) { t += n; for (i = 0; i < n; i++) sum += b[i]; } close(p[0]);
	CHECK(reap() == 0); CHECK(t == 300000); CHECK(sum == 4950 * 3000);
}
static void swap(int procs, int mb) {	/* more than there is RAM */
	int k; pid_t p;
	for (k = 0; k < procs; k++) if ((p = fork()) == 0) {
		int n = mb * 256, i, r; unsigned *m = mmap(0, n * 4096, PROT_READ | PROT_WRITE, MAP_ANON | MAP_PRIVATE, -1, 0);
		if (m == MAP_FAILED) _exit(3);
		for (r = 0; r < 3; r++) {
			for (i = 0; i < n; i++) { if (r && (m[i * 1024] != i * 31 + k + r - 1 || m[i * 1024 + 1023] != ~(i * 31 + k + r - 1))) _exit(1); m[i * 1024] = i * 31 + k + r; m[i * 1024 + 1023] = ~(i * 31 + k + r); if (k == 0 && (i + 1) % (n / 2) == 0) progress(r * 2 + (i + 1) / (n / 2), 6); }
			if (getppid() == 1) _exit(4);
		}
		_exit(0);
	} else CHECK(p > 0);
	for (k = 0; k < procs; k++) { int s = reap(); CHECK(s == 0); if (s) printf("  status %x\n", s); }
}
static void stack(void) { struct rlimit r; getrlimit(RLIMIT_STACK, &r); r.rlim_cur = r.rlim_max; CHECK(setrlimit(RLIMIT_STACK, &r) == 0); CHECK(deep(1500) == 1500); }
static void swaps(void) { swap(5, 5); }
static void spawn(void) { int i; pid_t p; for (i = 0; i < 25; i++) { if ((p = fork()) == 0) { execl("/usr/bin/true", "true", (char *)0); _exit(9); } CHECK(p > 0); CHECK(reap() == 0); } }

int main(int c, char **v) {
	static const struct { const char *n; void (*f)(void); } t[] = { { "bad_pointers", bad_pointers }, { "faults", faults }, { "traps", traps }, { "cow", cow }, { "files", files }, { "pipes", pipes }, { "timers", timers }, { "fpu", fpu }, { "spawn", spawn }, { "stack", stack }, { "swap", swaps } };
	int i, j; setbuf(stdout, 0);
	for (i = 0; i < sizeof t / sizeof t[0]; i++) {
		int f = fails;
		for (j = 1; j < c && strcmp(v[j], t[i].n); j++) ;
		if (c > 1 && j == c) continue;
		printf("%s ", t[i].n); t[i].f(); if (f == fails) printf("ok\n");
	}
	printf("PT %s, %d failures\n", fails ? "FAILED" : "PASSED", fails); return fails != 0;
}
