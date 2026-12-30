#include "runtime_rtc.c"
#include <assert.h>
int main(void) {
    uint64_t u=UNIX_EPOCH_TICKS,t=0;
    char text[32];
    assert(!rtc_iso(text,&u,-210) && !strcmp(text,"1969-12-31T20:30:00.00-03:30"));
    assert(!rtc_parse(&t,text) && t==u);
    assert(!rtc_mail(text,&u,330) && !strcmp(text,"Thu, 01 Jan 1970 05:30:00 +0530"));
    assert(!rtc_parse(&t,text) && t==u);
    assert(!rtc_parse(&t,"2024-02-29T23:59:59.123456Z") && t%1000000==123456);
    assert(rtc_parse(&t,"2025-02-29T23:59:59Z")==RTC_PARSE);
    assert(rtc_parse(&t,"2025-01-01T12:00:00+25:00")==RTC_PARSE);
}
