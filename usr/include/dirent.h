#ifndef _DIRENT_H
#define _DIRENT_H

#ifndef NAME_MAX
#define NAME_MAX 255
#endif

#ifndef DT_UNKNOWN
#define DT_UNKNOWN 0
#endif
#ifndef DT_REG
#define DT_REG 1
#endif
#ifndef DT_DIR
#define DT_DIR 2
#endif
#ifndef DT_LNK
#define DT_LNK 3
#endif

struct dirent {
    unsigned int d_ino;
    unsigned int d_type;
    char         d_name[NAME_MAX + 1];
};

#ifndef __KERNEL__
int readdir(int fd, struct dirent *dirp);
#endif

#endif