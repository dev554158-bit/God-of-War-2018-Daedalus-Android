/* Sample independently of the renderer and the Java HUD. Never terminate the game. */
#include <dirent.h>
#include <pthread.h>
static int tlou_read(const char *path,char *out,size_t len) {
    int fd=open(path,O_RDONLY|O_CLOEXEC);
    if (fd<0) return 0;
    ssize_t n=read(fd,out,len-1);
    close(fd);
    if (n<1) return 0;
    if (out[n-1]=='\n') --n;
    out[n]=0;
    return 1;
}
static void tlou_sample(unsigned seconds) {
    char buf[768],path[96],wait[96];
    unsigned long pages=0;
    if (tlou_read("/proc/self/statm",buf,sizeof buf)) {
        char *p;
        (void)strtoul(buf,&p,10);
        pages=strtoul(p,NULL,10);
    }
    fprintf(stderr,"TLOU2 progress t=%us residentKiB=%lu\n",seconds,pages*((unsigned long)sysconf(_SC_PAGESIZE)/1024));
    DIR *d=opendir("/proc/self/task");
    if (!d) return;
    struct dirent *e;
    while ((e=readdir(d))) {
        int tid=atoi(e->d_name);
        if (tid<=0 || tid==gettid()) continue;
        snprintf(path,sizeof path,"/proc/self/task/%d/stat",tid);
        if (!tlou_read(path,buf,sizeof buf)) continue;
        char *name=strchr(buf,'('),*end=strrchr(buf,')');
        if (!name || !end || end<=name || end[1]!=' ' || !end[2] || end[3]!=' ') continue;
        *end=0;
        char *pos=end+4;
        for (int i=4;i<14;i++) (void)strtoll(pos,&pos,10);
        unsigned long long ticks=strtoull(pos,&pos,10);
        ticks+=strtoull(pos,NULL,10);
        snprintf(path,sizeof path,"/proc/self/task/%d/wchan",tid);
        if (!tlou_read(path,wait,sizeof wait)) strcpy(wait,"?");
        fprintf(stderr,"TLOU2 task tid=%d name=%.24s state=%c cpuTicks=%llu wait=%.48s\n",
                tid,name+1,end[2],ticks,wait);
    }
    closedir(d);
}
static void *tlou_sampler(void *unused) {
    (void)unused;
    const unsigned times[]={5,12,25,45};
    unsigned previous=0;
    for (size_t i=0;i<sizeof times/sizeof times[0];i++) {
        sleep(times[i]-previous);
        tlou_sample(times[i]);
        previous=times[i];
    }
    return NULL;
}
static void tlou_progress_start(void) {
    pthread_t thread;
    if (!pthread_create(&thread,NULL,tlou_sampler,NULL)) pthread_detach(thread);
}
