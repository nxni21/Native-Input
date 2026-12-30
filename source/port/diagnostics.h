// Only fixed messages, action states, counters and numeric build information.
// Never include raw input, profile contents, filenames or environment values.
#include <fcntl.h>
#include <stdarg.h>
#include <sys/stat.h>
#include <time.h>
static pthread_mutex_t diagLock = PTHREAD_MUTEX_INITIALIZER;
static FILE *diagFile;
static char diagName[4096], diagOld[4108], diagHeader[512];
static long diagStart;
static void diagRotate(void) {
  if (diagFile) fclose(diagFile);
  diagFile = NULL;
  if (access(diagName, F_OK) == 0 && rename(diagName, diagOld)) return;
  int fd = open(diagName, O_WRONLY|O_CREAT|O_EXCL|O_CLOEXEC|O_NOFOLLOW, 0600);
  if (fd < 0) return;
  diagFile = fdopen(fd, "w");
  if (!diagFile) { close(fd); return; }
  setvbuf(diagFile, NULL, _IOLBF, 0);
  fputs(diagHeader, diagFile);
}
static void diagOpen(void) {
  char dir[4096];
  size_t len = api.data_dir.len;
  if (!api.data_dir.data || !len || len >= sizeof dir ||
      memchr(api.data_dir.data, 0, len)) return;
  memcpy(dir, api.data_dir.data, len);
  dir[len] = 0;
  mkdir(dir, 0700);
  if (snprintf(diagName, sizeof diagName, "%s/native-input.log", dir)
      >= (int)sizeof diagName) return;
  snprintf(diagOld, sizeof diagOld, "%s.previous", diagName);
  pthread_mutex_lock(&diagLock);
  diagStart = milliseconds();
  snprintf(diagHeader, sizeof diagHeader,
           "Native Input 2.6.0 | Linux x86-64 | ABI=%u host_size=%zu title_stamp=%08x\n"
           "Session UTC epoch=%lld | timestamps in ms since startup\n",
           (unsigned)api.abi_version, (size_t)api.size, (unsigned)api.title_timestamp,
           (long long)time(NULL));
  diagRotate();
  pthread_mutex_unlock(&diagLock);
}
static void diag(const char *fmt, ...) __attribute__((format(printf,1,2)));
static void diag(const char *fmt, ...) {
  if (pthread_mutex_trylock(&diagLock)) return;
  if (diagFile && ftell(diagFile) >= 512*1024) diagRotate();
  if (diagFile) {
    va_list ap;
    va_start(ap, fmt);
    fprintf(diagFile, "%9ld ", milliseconds()-diagStart);
    vfprintf(diagFile, fmt, ap);
    va_end(ap);
  }
  pthread_mutex_unlock(&diagLock);
}
static void diagClose(void) {
  pthread_mutex_lock(&diagLock);
  if (diagFile) fclose(diagFile);
  diagFile = NULL;
  pthread_mutex_unlock(&diagLock);
}
