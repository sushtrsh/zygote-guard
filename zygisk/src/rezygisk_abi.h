#ifndef ZG_REZYGISK_ABI_H
#define ZG_REZYGISK_ABI_H

/* Zygisk ABI subset */

#include <stdbool.h>
#include <stdint.h>
#include <sys/types.h>

#include <jni.h>

#define ZG_ZYGISK_API_VERSION 4

enum zg_zygisk_option {
  ZG_FORCE_DENYLIST_UNMOUNT = 0,
  ZG_DLCLOSE_MODULE_LIBRARY = 1
};

struct zg_app_specialize_args_v4 {
  jint *uid;
  jint *gid;
  jintArray *gids;
  jint *runtime_flags;
  jobjectArray *rlimits;
  jint *mount_external;
  jstring *se_info;
  jstring *nice_name;
  jstring *instruction_set;
  jstring *app_data_dir;

  jintArray *fds_to_ignore;
  jboolean *is_child_zygote;
  jboolean *is_top_app;
  jobjectArray *pkg_data_info_list;
  jobjectArray *whitelisted_data_info_list;
  jboolean *mount_data_dirs;
  jboolean *mount_storage_dirs;
};

struct zg_module_abi {
  long api_version;
  void *impl;

  void (*pre_app_specialize)(void *, void *);
  void (*post_app_specialize)(void *, const void *);
  void (*pre_server_specialize)(void *, void *);
  void (*post_server_specialize)(void *, const void *);
};

struct zg_api {
  void *impl;
  bool (*register_module)(struct zg_api *, struct zg_module_abi const *);

  void (*hook_jni_native_methods)(JNIEnv *, const char *, JNINativeMethod *, int);
  void (*plt_hook_register)(const char *, const char *, void *, void **);
  void (*plt_hook_exclude)(const char *, const char *);
  bool (*plt_hook_commit)(void);
  int (*connect_companion)(void *);
  void (*set_option)(void *, enum zg_zygisk_option);
  int (*get_module_dir)(void *);
  uint32_t (*get_flags)(void);
};

#endif /* ZG_REZYGISK_ABI_H */
