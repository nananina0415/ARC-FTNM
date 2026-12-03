#ifndef CDOGS_NNIX_DIRENT_H
#define CDOGS_NNIX_DIRENT_H

typedef struct cdogs_directory DIR;

struct dirent {
    char d_name[256];
};

DIR *opendir(const char *path);
struct dirent *readdir(DIR *directory);
int closedir(DIR *directory);

#endif
