#ifndef _WIN32
#include <sys/time.h>
#include <sys/select.h>
static ABI int64_t guest_metadata(const char *p,int mode,const struct timeval *tv) {
    if (!p) return sce(-EFAULT);
    if (game_path(p)) return sce(-EROFS);
    char path[1024];
    int e=translate(p,path,sizeof path);
    if (e) return sce(-e);
    int rc=mode<0 ? utimes(path,tv) : chmod(path,mode&0777);
    return rc ? sce(-errno) : 0;
}
static ABI int64_t guest_chmod(const char *p,unsigned mode) { return guest_metadata(p,mode&0777,NULL); }
static ABI int64_t guest_utimes(const char *p,const struct timeval *tv) { return guest_metadata(p,-1,tv); }
static ABI int guest_select(int n,fd_set *r,fd_set *w,fd_set *x,struct timeval *timeout) {
    if (n<0 || n>MAX_FILES || n>FD_SETSIZE) return (int)posix(-EINVAL);
    fd_set *sets[]={r,w,x},native[3];
    int map[MAX_FILES],limit=0;
    for (int j=0;j<3;j++) FD_ZERO(&native[j]);
    pthread_mutex_lock(&lock);
    for (int i=0;i<n;i++) {
        map[i]=-1;
        for (int j=0;j<3;j++) if (sets[j] && FD_ISSET(i,sets[j])) {
            int h=host_fd(i);
            if (h<0 || h>=FD_SETSIZE) {
                pthread_mutex_unlock(&lock);
                return (int)posix(-EBADF);
            }
            map[i]=h;
            FD_SET(h,&native[j]);
            if (limit<=h) limit=h+1;
        }
    }
    pthread_mutex_unlock(&lock);
    int rc=select(limit,&native[0],&native[1],&native[2],timeout);
    if (rc<0) return (int)posix(-errno);
    int count=0;
    for (int i=0;i<n;i++) for (int j=0;j<3;j++) if (sets[j] && FD_ISSET(i,sets[j])) {
        if (map[i]>=0 && FD_ISSET(map[i],&native[j])) count++;
        else FD_CLR(i,sets[j]);
    }
    return count;
}
#endif
