// Included after rcore.c. Share its callback slots and platform-specific file macros.
#include <stdint.h>

unsigned char *brl_storage_read_hook(const char *name, bool text, int *size, bool *handled)
{
    *handled = text ? loadFileText != NULL : loadFileData != NULL;
    if (!*handled) return NULL;
    if (!text) return loadFileData(name, size);
    char *result = loadFileText(name);
    if (result) *size = (int)strlen(result);
    return (unsigned char *)result;
}

// A negative result distinguishes an unset hook from a failing callback.
int brl_storage_write_hook(const char *name, const unsigned char *data, int size)
{
    return saveFileData ? (int)saveFileData(name, data, size) : -1;
}

int brl_storage_text_hook(const char *name, const char *text)
{
    return saveFileText ? (int)saveFileText(name, text) : -1;
}

int64_t brl_storage_size(FILE *file)
{
    if (fseek(file, 0, SEEK_END)) return -1;
    long size = ftell(file);
    return fseek(file, 0, SEEK_SET) ? -1 : size;
}

int brl_storage_stat(const char *name, int64_t *modified)
{
    struct stat s;
    if (stat(name, &s)) return 0;
    *modified = s.st_mtime;
    if (S_ISREG(s.st_mode)) return 1;
    if (S_ISDIR(s.st_mode)) return 2;
    return 3;
}

int brl_storage_mkdir(const char *name) { return MKDIR(name); }
int brl_storage_chdir(const char *name) { return CHDIR(name); }
int brl_storage_access(const char *name) { return ACCESS(name); }
int brl_storage_path_limit(void) { return MAX_FILEPATH_LENGTH; }
const char *brl_storage_entry(DIR *dir)
{
    struct dirent *entry = readdir(dir);
    return entry ? entry->d_name : NULL;
}

FilePathList brl_storage_dropped(void)
{
    return (FilePathList){ .count = CORE.Window.dropFileCount, .paths = CORE.Window.dropFilepaths };
}

const char *brl_dropped_path(unsigned int index) {
    if (index >= CORE.Window.dropFileCount || !CORE.Window.dropFilepaths) return NULL;
    return CORE.Window.dropFilepaths[index];
}

void brl_release_dropped(void) {
    FilePathList list = brl_storage_dropped();
    CORE.Window.dropFileCount = 0;
    CORE.Window.dropFilepaths = NULL;
    if (list.paths) UnloadDirectoryFiles(list);
}

bool brl_storage_identity(const char *path, uint64_t *device, uint64_t *inode)
{
#if defined(_WIN32)
    return false;
#else
    struct stat s;
    if (stat(path, &s)) return false;
    *device = s.st_dev;
    *inode = s.st_ino;
    return true;
#endif
}
