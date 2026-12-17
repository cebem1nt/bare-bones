/*
 * Fetches more detailed information about directory.
 * Also counts types of files in a directory
 *
 * TODO Multithreading
 * 
 * ./a.out /home/cebem1nt/wsp  0.36s user 2.24s system 98% cpu 2.634 total
 */

#define _GNU_SOURCE
#include <stddef.h>
#include <sys/stat.h>
#include <linux/limits.h>
#include <pwd.h>
#include <grp.h>
#include <string.h>
#include <fcntl.h>
#include <stdlib.h>
#include <dirent.h>
#include <stdio.h>
#include <unistd.h>
#include <time.h>

#define MODE_STR_SIZE 11 // 10 + 1 for '\0'

struct info {
    long double size;
    long n_blk, n_char, n_dir, n_pipe, n_slink, 
         n_reg, n_sock, n_nread, n_unknown;
};


int classify(struct stat* s, struct info* inf) 
{
    switch (s->st_mode & S_IFMT) {
        case S_IFBLK:   return inf->n_blk++;     
        case S_IFCHR:   return inf->n_char++;    
        case S_IFDIR:   return inf->n_dir++;     
        case S_IFIFO:   return inf->n_pipe++;    
        case S_IFLNK:   return inf->n_slink++;   
        case S_IFREG:   return inf->n_reg++;     
        case S_IFSOCK:  return inf->n_sock++;    
        default:        return inf->n_unknown++; 
    }
}

void get_mode_pretty(struct statx* sx, char buf[MODE_STR_SIZE])
{
    switch (sx->stx_mode & S_IFMT) {
        case S_IFREG:  buf[0] = '-'; break;
        case S_IFDIR:  buf[0] = 'd'; break;
        case S_IFLNK:  buf[0] = 'l'; break;
        case S_IFCHR:  buf[0] = 'c'; break;
        case S_IFBLK:  buf[0] = 'b'; break;
        case S_IFSOCK: buf[0] = 's'; break;
        case S_IFIFO:  buf[0] = 'p'; break;
        default:       buf[0] = '?'; break;
    }

    buf[1] = (sx->stx_mode & S_IRUSR) ? 'r' : '-';
    buf[2] = (sx->stx_mode & S_IWUSR) ? 'w' : '-';
    buf[3] = (sx->stx_mode & S_IXUSR) ? 'x' : '-';

    buf[4] = (sx->stx_mode & S_IRGRP) ? 'r' : '-';
    buf[5] = (sx->stx_mode & S_IWGRP) ? 'w' : '-';
    buf[6] = (sx->stx_mode & S_IXGRP) ? 'x' : '-';

    buf[7] = (sx->stx_mode & S_IROTH) ? 'r' : '-';
    buf[8] = (sx->stx_mode & S_IWOTH) ? 'w' : '-';
    buf[9] = (sx->stx_mode & S_IXOTH) ? 'x' : '-';

    buf[10] = '\0';

    // setuid/setgid/sticky bits
    if (sx->stx_mode & S_ISUID)
        buf[3] = (buf[3] == 'x') ? 's' : 'S';

    if (sx->stx_mode & S_ISGID)
        buf[6] = (buf[6] == 'x') ? 's' : 'S';
    
    if (sx->stx_mode & S_ISVTX)
        buf[9] = (buf[9] == 'x') ? 't' : 'T';

}

const char* uid_to_name(uid_t uid)
{
    struct passwd* pw = getpwuid(uid);
    return pw ? pw->pw_name : NULL;
}

const char* gid_to_name(gid_t gid)
{
    struct group* gr = getgrgid(gid);
    return gr ? gr->gr_name : NULL;
}

void print_stat(char* dir) 
{
    struct statx sx;
    
    if (statx(AT_FDCWD, dir, AT_STATX_SYNC_AS_STAT, STATX_MTIME | STATX_BTIME | STATX_ATIME, &sx) == -1) {
        perror("statx");
        exit(1);
    }

    char mode[MODE_STR_SIZE];
    get_mode_pretty(&sx, mode);

    const char* uname = gid_to_name(sx.stx_uid);
    const char* gname = gid_to_name(sx.stx_gid);

    printf("  Path: %s", dir);

    if (S_ISLNK(sx.stx_mode)) {
        char buf[PATH_MAX];

        size_t n = readlink(dir, buf, PATH_MAX);
        buf[n+1] = '\0';  

        printf(" -> %s", buf);
    }

    putchar('\n');
    printf("  Size: %llu\t Blocks: %llu\t IO Block: %u\n", sx.stx_size, sx.stx_blocks, sx.stx_blksize);
    printf("Device: [%u,%u]\t Links: %u\t Inode: %llu\n", 
            sx.stx_dev_major, sx.stx_dev_minor, sx.stx_nlink, sx.stx_ino);

    printf("  Mode: (%u/%s)\t Uid: %u/%s\t Gid: %u/%s\n", 
            sx.stx_mode, mode, sx.stx_uid, uname, sx.stx_gid, gname);

    
    if (sx.stx_mask & STATX_ATIME) {
        time_t time = sx.stx_atime.tv_sec;
        printf("Access: %s", ctime(&time));
    }

    if (sx.stx_mask & STATX_MTIME) {
        time_t time = sx.stx_mtime.tv_sec;
        printf("Modify: %s", ctime(&time));
    }

    if (sx.stx_mask & STATX_BTIME) {
        time_t time = sx.stx_btime.tv_sec;
        printf(" Birth: %s", ctime(&time));
    }
}

int traverse(char* path, struct info* inf) 
{
    struct dirent* dirp;
    struct stat buf;
    char*  end;
    DIR*   dp;

    if (lstat(path, &buf) == -1)
        return inf->n_unknown++;

    inf->size += buf.st_size;
    
    if (S_ISDIR(buf.st_mode) == 0)
        return classify(&buf, inf);
    
    if ((dp = opendir(path)) == NULL)
        return inf->n_nread++;

    end = path + strlen(path);

    // Intresting thing, readdir doesnt care about
    // amount of slashes in part of directory, nor anything
    // on linux. You can try cd or ls with multiple ///
    *end++ = '/';
    *end = '\0';

    inf->n_dir++;
    while ((dirp = readdir(dp)) != NULL) {
        if (strcmp(dirp->d_name, ".") == 0 || strcmp(dirp->d_name, "..") == 0) 
            continue;
        
        strcat(path, dirp->d_name);
        traverse(path, inf);
        *end = '\0';
    }

    closedir(dp);
    return 0;
}

int main(int argc, char** argv) 
{
    if (argc != 2) {
        printf("usage: dstat <starting-path>\n");
        return 1;
    }

    if (strlen(argv[0]) + 1 > PATH_MAX) {
        fprintf(stderr, "Given path length is bigger than %i", PATH_MAX);
        return 1;
    }

    struct info inf = {0};
    char path[PATH_MAX];

    strncpy(path, argv[1], PATH_MAX);
    path[PATH_MAX - 1] = '\0';

    traverse(path, &inf);
    
    unsigned long n_total = inf.n_reg + inf.n_blk + inf.n_char + 
                            inf.n_dir + inf.n_nread + inf.n_pipe + 
                            inf.n_slink + inf.n_sock + inf.n_unknown;

    print_stat(argv[1]);

    putchar('\n');
    printf(" Total elements: %lu\n", n_total);
    printf("    Directories: %lu\n", inf.n_dir);
    printf("  Regular files: %lu\n", inf.n_reg);
    printf(" Symbolic links: %lu\n", inf.n_slink);
    
    if (inf.n_sock > 0)    printf("   Socket files: %lu\n", inf.n_sock);
    if (inf.n_pipe > 0)    printf("     FIFO/pipes: %lu\n", inf.n_pipe);
    if (inf.n_blk > 0)     printf("    Block files: %lu\n", inf.n_blk);
    if (inf.n_char > 0)    printf("     Char files: %lu\n", inf.n_char);
    if (inf.n_nread > 0)   printf("  Couldn't read: %lu\n", inf.n_nread);
    if (inf.n_unknown > 0) printf(" Unknown files?: %lu\n", inf.n_unknown);

    int   n = 0;
    char* measure[] = {"Bytes", "KiB", "MiB", "GiB"};

    for (; inf.size > 1024; ++n) {
        inf.size /= 1024;
    }

    printf("     Total size: %.2Lf %s\n", inf.size, measure[n]);
    return 0;
}