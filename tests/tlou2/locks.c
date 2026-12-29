#include "runtime_rwlock.c"
#include <assert.h>
int main(void) {
    Rwlock *lock=NULL;
    assert(posix_read_lock(NULL)==22);
    assert(!posix_read_lock(&lock));
    assert(!posix_unlock_lock(&lock));
    assert(!posix_write_lock(&lock));
    assert(posix_read_lock(&lock)==11);
    assert(!posix_unlock_lock(&lock));
    assert(!rw_destroy(&lock));
}
