#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "backend.h"

#ifdef HAIKYU_WINDOWS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include "fatfs/ff.h"
#include "sys.h"
#endif

enum { SETTINGS_PATH_BYTES = 64, SETTINGS_VALUE_BYTES = 1024 };

static bool settings_path(char path[SETTINGS_PATH_BYTES], const char *key)
{
    const char prefix[] = HAIKYU_FILE_ROOT "haikyu-";
    const char extension[] = ".cfg";
    size_t length = strlen(key);
    if (!length || length + sizeof prefix + sizeof extension > SETTINGS_PATH_BYTES)
        return false;
    for (size_t i = 0; i < length; ++i) {
        char ch = key[i];
        if (!(ch >= 'a' && ch <= 'z') && !(ch >= '0' && ch <= '9') && ch != '_' && ch != '-')
            return false;
    }
    sprintf(path, "%s%s%s", prefix, key, extension);
    return true;
}

static void recover_settings(const char *path, const char *backup)
{
#ifdef HAIKYU_WINDOWS
    (void)path;
    (void)backup;
#else
    kernel_init_fs();
    if (f_stat(path, NULL) == FR_NO_FILE && f_stat(backup, NULL) == FR_OK)
        f_rename(backup, path);
#endif
}

static void delete_temporary(const char *temporary)
{
#ifdef HAIKYU_WINDOWS
    remove(temporary);
#else
    f_unlink(temporary);
#endif
}

static bool replace_settings(const char *path, const char *temporary, const char *backup)
{
#ifdef HAIKYU_WINDOWS
    (void)backup;
    return MoveFileExA(temporary, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
#else
    FRESULT replaced = f_rename(temporary, path);
    if (replaced == FR_EXIST) {
        FRESULT removed = f_unlink(backup);
        if ((removed == FR_OK || removed == FR_NO_FILE) && f_rename(path, backup) == FR_OK) {
            /* 저장 도중 전원이 꺼져도 마지막 설정을 백업 이름에서 복구할 수 있다. */
            replaced = f_rename(temporary, path);
            if (replaced == FR_OK)
                f_unlink(backup);
            else
                recover_settings(path, backup);
        }
    }
    return replaced == FR_OK;
#endif
}

char *haikyu_local_storage_get_item(const char *key)
{
    char path[SETTINGS_PATH_BYTES], backup[SETTINGS_PATH_BYTES + sizeof ".bak"];
    if (!settings_path(path, key))
        return NULL;
    sprintf(backup, "%s.bak", path);
    recover_settings(path, backup);
    FILE *file = fopen(path, "rb");
    if (!file)
        return NULL;
    long size = fseek(file, 0, SEEK_END) == 0 ? ftell(file) : -1;
    char *value = size >= 0 && size <= SETTINGS_VALUE_BYTES ? malloc(size + 1) : NULL;
    if (value) {
        if (fseek(file, 0, SEEK_SET) == 0 && fread(value, 1, size, file) == (size_t)size) {
            value[size] = '\0';
        } else {
            free(value);
            value = NULL;
        }
    }
    fclose(file);
    return value;
}

bool haikyu_local_storage_set_item(const char *key, const char *value)
{
    char path[SETTINGS_PATH_BYTES], backup[SETTINGS_PATH_BYTES + sizeof ".bak"];
    char temporary[SETTINGS_PATH_BYTES + sizeof ".4294967295.tmp"];
    size_t length = strlen(value);
    if (length > SETTINGS_VALUE_BYTES || !settings_path(path, key))
        return false;
    sprintf(backup, "%s.bak", path);
#ifdef HAIKYU_WINDOWS
    sprintf(temporary, "%s.%lu.tmp", path, (unsigned long)GetCurrentProcessId());
#else
    sprintf(temporary, "%s.tmp", path);
#endif
    recover_settings(path, backup);
    FILE *file = fopen(temporary, "wb");
    if (!file)
        return false;
    bool written = fwrite(value, 1, length, file) == length;
    if (fclose(file) == 0 && written && replace_settings(path, temporary, backup))
        return true;
    delete_temporary(temporary);
    return false;
}

void haikyu_local_storage_free_item(char *value)
{
    free(value);
}
