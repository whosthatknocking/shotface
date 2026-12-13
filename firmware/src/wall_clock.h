#pragma once
#include <stdio.h>
#include <time.h>
#include <string.h>

// The USB fallback advances with uptime. A synchronized network clock wins.
struct WallClock {
    time_t offset=0;
    bool valid=false, dated=false;

    bool set(const char *input,time_t uptime) {
        int h,m,s,year,month,day;
        // Accept exactly HH:MM:SS and an optional complete ISO calendar date.
        size_t n=strlen(input);
        if (n!=8 && n!=19) return false;
        for (size_t i=0;i<n;++i) {
            char mark=i==2 || i==5 ? ':' : i==8 ? ' ' : i==13 || i==16 ? '-' : 0;
            if (mark ? input[i]!=mark : input[i]<'0' || input[i]>'9') return false;
        }
        char extra;
        int fields=sscanf(input,"%2d:%2d:%2d %4d-%2d-%2d%c",&h,&m,&s,&year,&month,&day,&extra);
        if ((fields!=3 && fields!=6) || h<0 || h>23 || m<0 || m>59 || s<0 || s>59)
            return false;
        time_t start=h*3600+m*60+s;
        if (fields==6) {
            if (year<1970 || month<1 || month>12 || day<1 || day>31) return false;
            tm local{};
            local.tm_year=year-1900;
            local.tm_mon=month-1;
            local.tm_mday=day;
            local.tm_hour=h;
            local.tm_min=m;
            local.tm_sec=s;
            local.tm_isdst=-1;
            start=mktime(&local);
            if (start==-1 || local.tm_mday!=day || local.tm_mon!=month-1 || local.tm_hour!=h || local.tm_min!=m) return false;
        }
        offset=start-uptime;
        dated=fields==6;
        valid=true;
        return true;
    }

    int read(time_t utc,time_t uptime,tm &local,bool &hasDate) const {
        bool synced=utc>=1704067200; // ESP32 system clock starts in 1970.
        hasDate=synced || dated;
        if (!synced && !valid) return -1;
        time_t current=synced ? utc : uptime+offset;
        if (hasDate) {
            localtime_r(&current,&local);
            return local.tm_hour*60+local.tm_min;
        }
        return current%86400/60;
    }

    static const char* formatTime(char (&out)[12],int minute,bool twelve) {
        if (minute<0) { strcpy(out,"--:--"); return ""; }
        int hour=minute/60;
        snprintf(out,sizeof(out),"%02d:%02d",twelve ? (hour+11)%12+1 : hour,minute%60);
        return twelve ? (hour<12?"AM":"PM") : "";
    }

    static void formatDate(char (&out)[32],const tm &local,bool dayFirst=false) {
        if (dayFirst) {
            char weekday[16]={}, month[8]={};
            strftime(weekday,sizeof(weekday),"%A",&local);
            strftime(month,sizeof(month),"%b",&local);
            snprintf(out,sizeof(out),"%s, %d %s",weekday,local.tm_mday,month);
            return;
        }
        size_t n=strftime(out,sizeof(out),"%A, %b ",&local);
        if (n) snprintf(out+n,sizeof(out)-n,"%d",local.tm_mday);
    }
};
