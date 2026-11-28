/* Zygote Guard */

#include <android/log.h>
#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <sys/types.h>
#include <unistd.h>

#include <jni.h>

#include "rezygisk_abi.h"

#define ZG_EXPORT __attribute__((visibility("default")))

#define TAG "ZygoteGuard"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, TAG, __VA_ARGS__)
#define LOGW(...) __android_log_print(ANDROID_LOG_WARN, TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, TAG, __VA_ARGS__)

#ifndef CONFIG_FILE
#define CONFIG_FILE "/data/adb/zygote_guard/denied.list"
#endif

#define PROC_MAX 256
#define ZYGOTE_SUFFIX "_zygote"

/* I/O */

static bool write_all(int fd, const void *buf, size_t len) {
  const char *p = buf;
  while (len > 0) {
    ssize_t n = write(fd, p, len);
    if (n < 0) {
      if (errno == EINTR) continue;
      return false;
    }
    p += n;
    len -= (size_t)n;
  }
  return true;
}

static bool read_all(int fd, void *buf, size_t len) {
  char *p = buf;
  while (len > 0) {
    ssize_t n = read(fd, p, len);
    if (n < 0) {
      if (errno == EINTR) continue;
      return false;
    }
    if (n == 0) return false;
    p += n;
    len -= (size_t)n;
  }
  return true;
}

/* Companion */

static void process_base_name(const char *proc, char *out, size_t out_size) {
  size_t i = 0;
  while (proc[i] != '\0' && proc[i] != ':' && i + 1 < out_size) {
    out[i] = proc[i];
    i++;
  }
  out[i] = '\0';
}

static bool is_denied(const char *proc) {
  char base[PROC_MAX];
  process_base_name(proc, base, sizeof(base));

  FILE *f = fopen(CONFIG_FILE, "re");
  if (!f) return false;

  bool found = false;
  char line[PROC_MAX];
  while (fgets(line, sizeof(line), f)) {
    /* trim */
    char *s = line;
    while (*s == ' ' || *s == '\t') s++;
    size_t n = strlen(s);
    while (n > 0 && (s[n - 1] == '\n' || s[n - 1] == '\r' || s[n - 1] == ' ' || s[n - 1] == '\t')) s[--n] = '\0';
    if (n == 0 || s[0] == '#') continue;

    if (strcmp(s, proc) == 0 || strcmp(s, base) == 0) {
      found = true;
      break;
    }
  }

  fclose(f);
  return found;
}

/* Protocol */
ZG_EXPORT void zygisk_companion_entry(int fd) {
  uint32_t len = 0;
  if (!read_all(fd, &len, sizeof(len)) || len == 0 || len >= PROC_MAX) return;

  char proc[PROC_MAX];
  if (!read_all(fd, proc, len)) return;
  proc[len] = '\0';

  uint8_t answer = is_denied(proc) ? 1 : 0;
  write_all(fd, &answer, sizeof(answer));
}

/* Module */

static struct zg_api *g_api = NULL;
static JNIEnv *g_env = NULL;

/* flag */
static volatile bool g_blocking = false;
static pid_t g_block_pid = 0;

typedef jclass (*class_for_name_fn)(JNIEnv *, jclass, jstring, jboolean, jobject);
static class_for_name_fn g_orig_class_for_name = NULL;

static jclass g_boot_loader_cls = NULL;
static jobject g_system_loader = NULL;

static void release_module(void) {
  if (g_api && g_api->set_option) g_api->set_option(g_api->impl, ZG_DLCLOSE_MODULE_LIBRARY);
}

/* query companion */
static bool ask_companion(const char *proc) {
  if (!g_api || !g_api->connect_companion) return false;

  int fd = g_api->connect_companion(g_api->impl);
  if (fd < 0) {
    LOGW("companion tidak terjangkau, %s dibiarkan jalan", proc);
    return false;
  }

  struct timeval tv = { .tv_sec = 2, .tv_usec = 0 };
  setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
  setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));

  bool denied = false;
  uint32_t len = (uint32_t)strlen(proc);
  uint8_t answer = 0;
  if (write_all(fd, &len, sizeof(len)) && write_all(fd, proc, len) && read_all(fd, &answer, sizeof(answer)))
    denied = (answer == 1);

  close(fd);
  return denied;
}

/* parse name */
static bool read_zygote_process_name(const struct zg_app_specialize_args_v4 *args, char *out, size_t out_size) {
  if (!args->nice_name || !*args->nice_name) return false;

  const char *nice = (*g_env)->GetStringUTFChars(g_env, *args->nice_name, NULL);
  if (!nice) {
    (*g_env)->ExceptionClear(g_env);
    return false;
  }

  bool ok = false;
  size_t n = strlen(nice);
  size_t suffix = sizeof(ZYGOTE_SUFFIX) - 1;
  if (n > suffix && n - suffix < out_size && strcmp(nice + n - suffix, ZYGOTE_SUFFIX) == 0) {
    memcpy(out, nice, n - suffix);
    out[n - suffix] = '\0';
    ok = true;
  }

  (*g_env)->ReleaseStringUTFChars(g_env, *args->nice_name, nice);
  return ok;
}

static void on_pre_app_specialize(void *impl, void *raw) {
  (void)impl;
  struct zg_app_specialize_args_v4 *args = raw;

  g_blocking = false;

  /* fast path */
  if (!args || !args->is_child_zygote || !*args->is_child_zygote) {
    release_module();
    return;
  }

  char proc[PROC_MAX];
  if (!read_zygote_process_name(args, proc, sizeof(proc))) {
    release_module();
    return;
  }

  if (!ask_companion(proc)) {
    release_module();
    return;
  }

  g_blocking = true;
  g_block_pid = getpid();
  LOGI("app zygote %s ada di deny list, preload akan diblokir (pid %d)", proc, (int)g_block_pid);
}

/* allowlist */
static bool is_framework_class(const char *name) {
  static const char *const prefixes[] = {
    "java.", "javax.", "android.", "com.android.", "dalvik.", "libcore.", "sun.", "jdk.",
    "org.json.", "org.w3c.", "org.xml.", "org.xmlpull.", "org.apache.harmony.", "org.apache.http.",
  };

  if (name[0] == '[') return true;
  for (size_t i = 0; i < sizeof(prefixes) / sizeof(prefixes[0]); i++) {
    if (strncmp(name, prefixes[i], strlen(prefixes[i])) == 0) return true;
  }
  return false;
}

/* loader check */
static bool is_framework_loader(JNIEnv *env, jobject loader) {
  if (g_boot_loader_cls && (*env)->IsInstanceOf(env, loader, g_boot_loader_cls)) return true;
  if (g_system_loader && (*env)->IsSameObject(env, loader, g_system_loader)) return true;
  return false;
}

static jclass JNICALL hook_class_for_name(JNIEnv *env, jclass clazz, jstring name, jboolean init, jobject loader) {
  class_for_name_fn orig = g_orig_class_for_name;

  /* pid check */
  if (g_blocking && orig && getpid() == g_block_pid && name != NULL && loader != NULL &&
      !is_framework_loader(env, loader)) {
    /* buffer size */
    char buf[128];
    memset(buf, 0, sizeof(buf));
    jsize len = (*env)->GetStringLength(env, name);
    if (len > 40) len = 40;
    (*env)->GetStringUTFRegion(env, name, 0, len, buf);
    buf[sizeof(buf) - 1] = '\0';

    if (!is_framework_class(buf)) {
      LOGI("preload diblokir: ClassNotFoundException untuk kelas app");
      jclass cnfe = (*env)->FindClass(env, "java/lang/ClassNotFoundException");
      if (cnfe) {
        (*env)->ThrowNew(env, cnfe, "blocked by zygote guard");
        (*env)->DeleteLocalRef(env, cnfe);
      }
      return NULL;
    }
  }

  if (!orig) return NULL;
  return orig(env, clazz, name, init, loader);
}

static void cache_loaders(JNIEnv *env) {
  jclass boot = (*env)->FindClass(env, "java/lang/BootClassLoader");
  if (boot) {
    g_boot_loader_cls = (*env)->NewGlobalRef(env, boot);
    (*env)->DeleteLocalRef(env, boot);
  } else {
    (*env)->ExceptionClear(env);
    LOGW("BootClassLoader tidak ketemu, pakai cek prefix saja");
  }

  jclass cl = (*env)->FindClass(env, "java/lang/ClassLoader");
  if (!cl) {
    (*env)->ExceptionClear(env);
    return;
  }
  jmethodID mid = (*env)->GetStaticMethodID(env, cl, "getSystemClassLoader", "()Ljava/lang/ClassLoader;");
  if (mid) {
    jobject sys = (*env)->CallStaticObjectMethod(env, cl, mid);
    if ((*env)->ExceptionCheck(env)) {
      (*env)->ExceptionClear(env);
    } else if (sys) {
      g_system_loader = (*env)->NewGlobalRef(env, sys);
      (*env)->DeleteLocalRef(env, sys);
    }
  } else {
    (*env)->ExceptionClear(env);
  }
  (*env)->DeleteLocalRef(env, cl);
}

static void on_post_app_specialize(void *impl, const void *raw) {
  (void)impl;
  (void)raw;

  if (!g_blocking) return;

  cache_loaders(g_env);

  JNINativeMethod nm = {
    .name = "classForName",
    .signature = "(Ljava/lang/String;ZLjava/lang/ClassLoader;)Ljava/lang/Class;",
    .fnPtr = (void *)hook_class_for_name,
  };

  g_api->hook_jni_native_methods(g_env, "java/lang/Class", &nm, 1);

  /* hook check */
  if (!nm.fnPtr) {
    LOGE("gagal hook Class.classForName, preload TIDAK diblokir");
    g_blocking = false;
    release_module();
    return;
  }

  g_orig_class_for_name = (class_for_name_fn)nm.fnPtr;
  LOGI("Class.classForName ter-hook di app zygote");
}

static void on_pre_server_specialize(void *impl, void *raw) {
  (void)impl;
  (void)raw;
  release_module();
}

static void on_post_server_specialize(void *impl, const void *raw) {
  (void)impl;
  (void)raw;
}

ZG_EXPORT void zygisk_module_entry(void *api, void *env) {
  static struct zg_module_abi abi = {
    .api_version = ZG_ZYGISK_API_VERSION,
    .impl = NULL,
    .pre_app_specialize = on_pre_app_specialize,
    .post_app_specialize = on_post_app_specialize,
    .pre_server_specialize = on_pre_server_specialize,
    .post_server_specialize = on_post_server_specialize,
  };

  g_api = api;
  g_env = env;

  if (!g_api->register_module(g_api, &abi)) LOGE("register_module gagal");
}
