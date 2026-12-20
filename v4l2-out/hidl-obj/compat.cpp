#include <cerrno>
#include <cstdarg>
#include <cstdlib>
#include <cstring>
#include <log/log.h>
extern "C" {
int __android_log_write(int, const char *, const char *) { return 0; }
int __android_log_print(int, const char *, const char *, ...) { return 0; }
int __android_log_vprint(int, const char *, const char *, va_list) { return 0; }
void __android_log_assert(const char *, const char *, const char *, ...) { abort(); }
void __android_log_write_log_message(struct __android_log_message *) {}
void __android_log_set_logger(__android_logger_function) {}
void __android_log_logd_logger(const struct __android_log_message *) {}
void __android_log_stderr_logger(const struct __android_log_message *) {}
void __android_log_set_aborter(__android_aborter_function) {}
void __android_log_call_aborter(const char *) {}
void __android_log_default_aborter(const char *) { abort(); }
int32_t __android_log_get_minimum_priority(void) { return ANDROID_LOG_DEFAULT; }
int32_t __android_log_set_minimum_priority(int32_t) { return 0; }
int __android_log_is_loggable(int, const char *, int) { return 0; }
int __android_log_is_loggable_len(int, const char *, size_t, int) { return 0; }
void __android_log_set_default_tag(const char *) {}
int posix_strerror_r(int errnum, char *buf, size_t buflen) {
    const char *s = strerror(errnum);
    if (!s) return EINVAL;
    if (strlen(s) >= buflen) {
        if (buflen) {
            memcpy(buf, s, buflen - 1);
            buf[buflen - 1] = 0;
        }
        return ERANGE;
    }
    strcpy(buf, s);
    return 0;
}
}
