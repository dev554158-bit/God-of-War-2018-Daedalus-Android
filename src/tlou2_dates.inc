#define RTC_PARSE ((int32_t)0x80b50007)
#define RTC_VALUE ((int32_t)0x80b50003)
static int32_t rtc_format(char *out,const uint64_t *ptr,int minutes,int iso) {
    if (!out) return ERR_INVALID_POINTER;
    uint64_t utc=ptr?*ptr:now_utc();
    if (minutes<=-1440 || minutes>=1440 || utc>=315537897600000000ULL) return RTC_VALUE;
    uint64_t tick=utc+(int64_t)minutes*60000000;
    if (tick>=315537897600000000ULL) return RTC_VALUE;
    DateTime t; from_tick(tick,&t);
    int off=minutes<0?-minutes:minutes;
    char zone[16],text[64];
    snprintf(zone,sizeof zone,iso?"%c%02d:%02d":"%c%02d%02d",minutes<0?'-':'+',off/60,off%60);
    if (iso) {
        snprintf(text,sizeof text,"%04u-%02u-%02uT%02u:%02u:%02u.%02u%s",t.year,t.month,t.day,
                 t.hour,t.minute,t.second,t.microsecond/10000,minutes?zone:"Z");
    } else {
        const char *days[]={"Sun","Mon","Tue","Wed","Thu","Fri","Sat"};
        const char *months[]={"Jan","Feb","Mar","Apr","May","Jun","Jul","Aug","Sep","Oct","Nov","Dec"};
        snprintf(text,sizeof text,"%s, %02u %s %04u %02u:%02u:%02u %s",days[rtc_day_of_week(t.year,t.month,t.day)],
                 t.day,months[t.month-1],t.year,t.hour,t.minute,t.second,zone);
    }
    memcpy(out,text,strlen(text)+1);
    return 0;
}
static ABI int32_t rtc_mail(char *out,const uint64_t *tick,int minutes) { return rtc_format(out,tick,minutes,0); }
static ABI int32_t rtc_iso(char *out,const uint64_t *tick,int minutes) { return rtc_format(out,tick,minutes,1); }
static ABI int32_t rtc_iso_local(char *out,const uint64_t *ptr) {
    uint64_t tick=ptr?*ptr:now_utc();
    if (tick>=315537897600000000ULL) return RTC_VALUE;
    return rtc_iso(out,&tick,(int)(local_offset(tick)/60000000));
}
static ABI int32_t rtc_parse(uint64_t *out,const char *s) {
    if (!out || !s) return ERR_INVALID_POINTER;
    unsigned y,m,d,h,min,sec,us=0;
    int n=0,zone=0;
    if (sscanf(s,"%4u-%2u-%2uT%2u:%2u:%2u%n",&y,&m,&d,&h,&min,&sec,&n)==6) {
        s+=n;
        if (*s=='.') {
            ++s;
            if (*s<'0'||*s>'9') return RTC_PARSE;
            for (unsigned mult=100000;*s>='0' && *s<='9';mult/=10) us+=(*s++-'0')*mult;
        }
    } else {
        char month[4];
        if (strlen(s)>4 && s[3]==',') s+=4;
        if (sscanf(s," %2u %3s %4u %2u:%2u:%2u%n",&d,month,&y,&h,&min,&sec,&n)!=6) return RTC_PARSE;
        for (m=1;m<=12;m++) if (!strncmp(month,&"JanFebMarAprMayJunJulAugSepOctNovDec"[3*(m-1)],3)) break;
        s+=n;
    }
    while (*s==' ') s++;
    if (*s=='+' || *s=='-') {
        int sign=*s++=='-'?-1:1;
        unsigned a,b;
        if (strlen(s)!= (strchr(s,':')?5u:4u) ||
            sscanf(s,strchr(s,':')?"%2u:%2u%n":"%2u%2u%n",&a,&b,&n)!=2 || s[n] || a>23 || b>59)
            return RTC_PARSE;
        zone=sign*(int)(a*60+b);
    } else if (strcmp(s,"Z") && strcmp(s,"GMT") && strcmp(s,"UTC")) return RTC_PARSE;
    if (y>9999 || m>12 || d>31 || h>23 || min>59 || sec>59) return RTC_PARSE;
    DateTime t={y,m,d,h,min,sec,us};
    if (validate(&t)) return RTC_PARSE;
    uint64_t tick=to_tick(&t)-(int64_t)zone*60000000;
    if (tick>=315537897600000000ULL) return RTC_PARSE;
    *out=tick;
    return 0;
}
