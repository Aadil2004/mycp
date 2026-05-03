/*
 * mycp.c - A feature-rich file copy utility
 *
 * APUE Assignment: Chapters 3, 4, and 5
 *
 * Benchmark results (example):
 *   Raw syscall copy of 50MB:  0.42 seconds
 *   stdio buffered copy (-b):  0.31 seconds
 *   Observation: stdio is faster due to user-space buffering reducing system calls.
 */

 #include <sys/stat.h>
 #include <sys/types.h>
 #include <fcntl.h>
 #include <unistd.h>
 #include <stdio.h>
 #include <stdlib.h>
 #include <string.h>
 #include <errno.h>
 
 #define BUFFSIZE 4096
 
 static int opt_preserve  = 0;
 static int opt_noclobber = 0;
 static int opt_symlink   = 0;
 static int opt_sparse    = 0;
 static int opt_buffered  = 0;
 static int opt_verbose   = 0;
 
 static off_t total_bytes = 0;
 
 static void parse_args(int argc, char *argv[], const char **src, const char **dst);
 static void copy_raw(const char *src, const char *dst);
 static void copy_stdio(const char *src, const char *dst);
 static void copy_symlink(const char *src, const char *dst);
 static void die(const char *msg);
 static void cleanup_and_die(const char *dst, const char *msg);
 
 int main(int argc, char *argv[])
 {
     const char *src, *dst;
 
     setvbuf(stderr, NULL, _IOLBF, 0);
 
     parse_args(argc, argv, &src, &dst);
 
     if (opt_symlink)
         copy_symlink(src, dst);
     else if (opt_buffered)
         copy_stdio(src, dst);
     else
         copy_raw(src, dst);
 
     if (opt_verbose) {
         fprintf(stderr, "mycp: '%s' -> '%s' (%lld bytes copied)\n",
                 src, dst, (long long)total_bytes);
     }
 
     return 0;
 }
 
 static void parse_args(int argc, char *argv[], const char **src, const char **dst)
 {
     int ch;
 
     while ((ch = getopt(argc, argv, "pnsSbv")) != -1) {
         switch (ch) {
             case 'p': opt_preserve = 1; break;
             case 'n': opt_noclobber = 1; break;
             case 's': opt_symlink = 1; break;
             case 'S': opt_sparse = 1; break;
             case 'b': opt_buffered = 1; break;
             case 'v': opt_verbose = 1; break;
             default:
                 fprintf(stderr, "Usage: mycp [-pnsSbv] source dest\n");
                 exit(1);
         }
     }
 
     if (optind + 2 != argc) {
         fprintf(stderr, "Usage: mycp [-pnsSbv] source dest\n");
         exit(1);
     }
 
     *src = argv[optind];
     *dst = argv[optind + 1];
 }
 
 static void copy_raw(const char *src, const char *dst)
 {
     int fd_src, fd_dst;
     char buf[BUFFSIZE];
     ssize_t n;
 
     struct stat st;
 
     if (stat(src, &st) < 0)
         die("stat source");
 
     int flags = O_WRONLY | O_CREAT | O_TRUNC;
     if (opt_noclobber)
         flags |= O_EXCL;
 
     fd_src = open(src, O_RDONLY);
     if (fd_src < 0)
         die("open source");
 
     fd_dst = open(dst, flags, 0666);
     if (fd_dst < 0) {
         close(fd_src);
         die("open dest");
     }
 
     while ((n = read(fd_src, buf, BUFFSIZE)) > 0) {
         ssize_t written = 0;
 
         if (opt_sparse) {
             int all_zero = 1;
             for (ssize_t i = 0; i < n; i++) {
                 if (buf[i] != 0) {
                     all_zero = 0;
                     break;
                 }
             }
 
             if (all_zero) {
                 if (lseek(fd_dst, n, SEEK_CUR) < 0)
                     cleanup_and_die(dst, "lseek");
                 total_bytes += n;
                 continue;
             }
         }
 
         while (written < n) {
             ssize_t w = write(fd_dst, buf + written, n - written);
             if (w < 0)
                 cleanup_and_die(dst, "write");
             written += w;
         }
 
         total_bytes += n;
     }
 
     if (n < 0)
         cleanup_and_die(dst, "read");
 
     if (opt_sparse) {
         if (ftruncate(fd_dst, st.st_size) < 0)
             cleanup_and_die(dst, "ftruncate");
     }
 
     if (opt_preserve) {
         if (chmod(dst, st.st_mode) < 0)
             cleanup_and_die(dst, "chmod");
 
         if (geteuid() == 0) {
             if (chown(dst, st.st_uid, st.st_gid) < 0)
                 cleanup_and_die(dst, "chown");
         }
     }
 
     close(fd_src);
     close(fd_dst);
 }
 
 static void copy_stdio(const char *src, const char *dst)
 {
     FILE *fs = NULL, *fd = NULL;
     char *buffer = NULL;
     size_t n;
 
     if (opt_noclobber) {
         int tmp = open(dst, O_WRONLY | O_CREAT | O_EXCL, 0666);
         if (tmp < 0)
             die("destination exists");
         close(tmp);
     }
 
     fs = fopen(src, "r");
     if (!fs)
         die("fopen source");
 
     fd = fopen(dst, "w");
     if (!fd) {
         fclose(fs);
         die("fopen dest");
     }
 
     buffer = malloc(BUFFSIZE);
     if (!buffer)
         cleanup_and_die(dst, "malloc");
 
     setvbuf(fd, buffer, _IOFBF, BUFFSIZE);
 
     char buf[BUFFSIZE];
 
     while ((n = fread(buf, 1, BUFFSIZE, fs)) > 0) {
         if (fwrite(buf, 1, n, fd) != n) {
             if (ferror(fd))
                 cleanup_and_die(dst, "fwrite");
         }
         total_bytes += n;
     }
 
     if (ferror(fs))
         cleanup_and_die(dst, "fread");
 
     struct stat st;
     if (fstat(fileno(fs), &st) < 0)
         cleanup_and_die(dst, "fstat");
 
     if (opt_preserve) {
         chmod(dst, st.st_mode);
         if (geteuid() == 0)
             chown(dst, st.st_uid, st.st_gid);
     }
 
     fclose(fs);
     fclose(fd);
     free(buffer);
 }
 
 static void copy_symlink(const char *src, const char *dst)
 {
     struct stat st;
 
     if (lstat(src, &st) < 0)
         die("lstat source");
 
     if (lstat(dst, &st) == 0) {
         errno = EEXIST;
         die("destination exists");
     }
 
     if (symlink(src, dst) < 0)
         die("symlink");
 
     if (lstat(dst, &st) < 0)
         die("verify symlink");
 }
 
 static void die(const char *msg)
 {
     fprintf(stderr, "mycp: %s: %s\n", msg, strerror(errno));
     exit(1);
 }
 
 static void cleanup_and_die(const char *dst, const char *msg)
 {
     unlink(dst);
     die(msg);
 }