// seeed_studio/shared/weather_core/host_tests/test_format.c
// Purpose:
//   Host-side unit tests for weather_core's pure modules —
//   format/{astronomy,derived,wind_rose,wind_arrows,day_records,i18n,iso_time}.c and
//   net/retry.c — compiled with
//   the host's C compiler, no ESP-IDF needed (run host_tests/run.sh).
//   Reference values match the other platforms' suites: USNO sunrise/sunset
//   for Seattle, published 2024 full/new moon times, NWS heat-index and
//   wind-chill charts, FAO-56 example 8.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "format/astronomy.h"
#include "format/derived.h"
#include "format/wind_rose.h"
#include "format/wind_arrows.h"
#include "format/day_records.h"
#include "format/i18n.h"
#include "format/iso_time.h"
#include "net/retry.h"
// Fails (prints and counts) unless a and b differ by at most d.
#define NEAR(a,b,d) do{ if(fabs((double)(a)-(double)(b))>(d)){printf("FAIL %s:%d %g vs %g\n",__FILE__,__LINE__,(double)(a),(double)(b));fails++;} }while(0)
// Fails (prints and counts) unless the condition c is true.
#define OK(c) do{ if(!(c)){printf("FAIL %s:%d %s\n",__FILE__,__LINE__,#c);fails++;} }while(0)
// Failed checks so far.
int fails=0;
// Minutes after local midnight of a real timestamp, for a UTC offset.
// t: Unix seconds. off: UTC offset, seconds east. Returns: [0, 1440) minutes.
static double mins(time_t t,long off){ long long l=(long long)t+off; return (double)(((l%86400)+86400)%86400)/60.0; }
// The printf conversion specifiers in `s`, in order, written into `out`
// separated by spaces ("%%" is skipped). Used to check every translation
// keeps its English key's arguments.
// s: NUL-terminated format string. out/size: destination buffer, size > 0.
// Returns: nothing.
static void specifiers(const char *s, char *out, size_t size){
  size_t n=0; out[0]=0;
  for(const char *p=s; *p; p++){
    if(*p!='%') continue;
    if(p[1]=='%'){ p++; continue; }
    const char *q=p+1; while(*q && !strchr("sdifuxXc",*q)) q++;
    n+=(size_t)snprintf(out+n,size-n,"%.*s ",(int)(q-p+1),p); p=q;
  }
}
// Runs every check in turn. Takes no arguments.
// Returns: 0 if all passed, 1 if any check failed.
int main(void){
  // Seattle 2026-06-21, PDT (-7h): sunrise 5:11, sunset 21:11
  long pdt=-7*3600; time_t noon=1782068400; // 2026-06-21 12:00 PDT = 19:00Z
  astronomy_day_summary_t s; astronomy_summary(47.6062,-122.3321,noon,pdt,&s);
  OK(s.sun.has_rise&&s.sun.has_set); NEAR(mins(s.sun.rise,pdt),311,3); NEAR(mins(s.sun.set,pdt),1271,3);
  astronomy_summary(78.2,15.6,1782043200,0,&s); OK(s.sun.up_all_day); OK(s.day_length_s==86400);
  astronomy_summary(78.2,15.6,1797854400,0,&s); OK(s.sun.down_all_day); OK(s.has_day_length&&s.day_length_s==0);
  astronomy_moon_phase_t p=astronomy_moon_phase(1713916140); OK(strcmp(p.name,"Full Moon")==0); OK(p.illumination>0.99);
  p=astronomy_moon_phase(1712600460); OK(strcmp(p.name,"New Moon")==0);
  NEAR(astronomy_next_phase(1712707200,180),1713916140,3600);
  astronomy_summary(47.6062,-122.3321,1713898800,pdt,&s); OK(s.moon.has_rise); NEAR((double)s.moon.rise-(double)s.sun.set,0,3600);
  double v; OK(derived_heat_index_c(32.22,70,&v)); NEAR(v*9/5+32,106,1); OK(!derived_heat_index_c(25,90,&v));
  OK(derived_wind_chill_c(-6.67,15/2.236936,&v)); NEAR(v*9/5+32,6,1); OK(!derived_wind_chill_c(12,10,&v)); OK(!derived_wind_chill_c(0,1,&v));
  double h,c; derived_degree_days(5,15,&h,&c); NEAR(h,8.333,0.01); NEAR(c,0,0);
  NEAR(derived_extraterrestrial_radiation(-20,246),32.2,0.1); NEAR(derived_extraterrestrial_radiation(80,355),0,0);
  NEAR(derived_hargreaves_et0(14.8,26.6,45.72,196),5.0,0.1);
  wind_rose_t r; wind_rose_init(&r); wind_rose_add(&r,11.24,1); wind_rose_add(&r,11.25,3); wind_rose_add(&r,359,9); wind_rose_add(&r,180,0.2);
  OK(r.total==4&&r.calm==1&&r.counts[0][0]==1&&r.counts[0][4]==1&&r.counts[1][1]==1); OK(wind_rose_prevailing_sector(&r)==0);
  sensecap_history_point_t dir[]={{1700000000,90},{1700000300,270}}, spd[]={{1700000010,5},{1700000150,5},{1700000290,5}};
  wind_rose_from_series(dir,2,spd,3,&r); OK(r.total==2); OK(r.counts[4][2]==1&&r.counts[12][2]==1);
  wind_rose_init(&r); wind_rose_add(&r,90,0.1); OK(wind_rose_prevailing_sector(&r)==-1);
  time_t st=1700000000, en=st+86400; day_record_t d={0};
  sensecap_history_point_t t[]={{st-3600,40},{st+3600,10},{st+5*3600,20}}, g[]={{st+7200,7.5}}, rn[]={{st+3600,5},{st+7200,7},{st+10800,0},{st+14400,1.5}};
  day_records_add_series(&d,"4097",t,3,st,en); day_records_add_series(&d,"4191",g,1,st,en); day_records_add_series(&d,"4213",rn,4,st,en);
  NEAR(d.tmax,20,0); NEAR(d.tmin,10,0); NEAR(d.gust,7.5,0); NEAR(d.rain,3.5,1e-6); OK(d.flags==7);
  OK(day_records_day_number(day_records_day_start(20000,pdt),pdt)==20000); OK(day_records_day_number(day_records_day_start(20000,pdt)-1,pdt)==19999);
  // 2026-10-31 = day 20757
  day_record_t days[]={{20757,30,-5,20,12,7},{20758,15,5,10,0,7},{20759,12,2,25,3,7},{20760,0,0,0,0,0}};
  station_records_t sr; day_records_compute(days,4,20759,&sr);
  OK(sr.high.valid&&sr.high.value==30&&sr.high.day==20757); OK(sr.low.value==-5); OK(sr.gust.value==25&&sr.gust.day==20759);
  OK(sr.wettest.value==12); OK(sr.day_count==3&&sr.since_day==20757);
  NEAR(sr.month_heating,(DERIVED_DEGREE_DAY_BASE_C-10)+(DERIVED_DEGREE_DAY_BASE_C-7),1e-5);
  char buf[32]; day_records_format_day(20757,20759,buf,sizeof buf); OK(strcmp(buf,"Oct 31")==0); day_records_format_day(20000,20759,buf,sizeof buf); OK(strcmp(buf,"Oct 4, 2024")==0);
  // Wind arrows: rotation, circular mean (350 and 10 average to north), bands, bucketing, trail.
  NEAR(wind_arrows_normalized(-90),270,1e-9); NEAR(wind_arrows_normalized(725),5,1e-9);
  NEAR(wind_arrows_rotation(WIND_ARROWS_FROM,10),10,1e-9); NEAR(wind_arrows_rotation(WIND_ARROWS_TO,10),190,1e-9); NEAR(wind_arrows_rotation(WIND_ARROWS_TO,350),170,1e-9);
  double mean, w1[]={350,10}, w2[]={0,180}, w3[]={90,180}; OK(wind_arrows_circular_mean(w1,2,&mean)); OK(mean<1e-6||mean>360-1e-6);
  OK(!wind_arrows_circular_mean(w2,2,&mean)); OK(!wind_arrows_circular_mean(w1,0,&mean)); OK(wind_arrows_circular_mean(w3,2,&mean)); NEAR(mean,135,1e-6);
  OK(fabs(wind_arrows_needle_scale(true,0)-0.6)<1e-9&&fabs(wind_arrows_needle_scale(true,-4)-0.6)<1e-9&&fabs(wind_arrows_needle_scale(true,4)-0.8)<1e-9&&fabs(wind_arrows_needle_scale(true,40)-1)<1e-9&&fabs(wind_arrows_needle_scale(false,0)-0.8)<1e-9);
  OK(wind_arrows_speed_band(-1)==0&&wind_arrows_speed_band(1.5)==1&&wind_arrows_speed_band(5.4)==1&&wind_arrows_speed_band(5.5)==2&&wind_arrows_speed_band(11)==3);
  sensecap_history_point_t wd[]={{1000,350},{1100,10},{5000,90},{9000,0},{9500,180},{99999,45}}, ws[]={{1050,2},{1060,4},{5010,8}};
  wind_arrow_t wa[WIND_ARROWS_MAX]; size_t wn=wind_arrows_build(wd,6,ws,3,1000,10000,3,wa,WIND_ARROWS_MAX);
  OK(wn==3); OK(wa[0].degrees<1e-6||wa[0].degrees>360-1e-6); OK(wa[0].has_speed); NEAR(wa[0].speed_mps,3,1e-9); NEAR((double)wa[0].time,2500,1);
  NEAR(wa[1].degrees,90,1e-6); NEAR(wa[1].speed_mps,8,1e-9); NEAR(wa[2].degrees,0,1e-6); OK(!wa[2].has_speed); // 0 and 180 cancel: the first reading wins
  OK(wind_arrows_build(wd,6,NULL,0,2000,3000,4,wa,WIND_ARROWS_MAX)==0); OK(wind_arrows_build(wd,6,NULL,0,1000,10000,500,wa,WIND_ARROWS_MAX)<=WIND_ARROWS_MAX);
  OK(wind_arrows_nearest(wd,6,5100)==2); OK(wind_arrows_nearest(wd,0,0)==-1);
  double tr10[WIND_ARROWS_TRAIL_MAX]; OK(wind_arrows_trail(wd,6,9000,8000,tr10,10)==3); NEAR(tr10[0],350,0); NEAR(tr10[2],90,0); OK(wind_arrows_trail(wd,6,500,100,tr10,10)==0);
  OK(wind_arrows_trail(wd,6,9600,9000,tr10,2)==2); NEAR(tr10[1],180,0);
  // i18n: language tags, lookups, the table's order and specifiers, dates.
  OK(i18n_lang_from_tag("fr-CA")==I18N_FR); OK(i18n_lang_from_tag("pt-BR")==I18N_PT_BR); OK(i18n_lang_from_tag("pt_br")==I18N_PT_BR);
  OK(i18n_lang_from_tag("pt")==I18N_PT_PT); OK(i18n_lang_from_tag("pt-PT")==I18N_PT_PT); OK(i18n_lang_from_tag("ja")==I18N_EN);
  OK(i18n_lang_from_tag("en-GB")==I18N_EN); OK(i18n_lang_from_tag(NULL)==I18N_EN); OK(i18n_lang_from_tag("deu")==I18N_EN);
  for(int l=0;l<I18N_LANG_COUNT;l++) OK((int)i18n_lang_from_tag(i18n_lang_tag((i18n_lang_t)l))==l);
  for(size_t i=1;i<I18N_STRING_COUNT;i++) OK(strcmp(I18N_STRINGS[i-1].english,I18N_STRINGS[i].english)<0);
  for(size_t i=0;i<I18N_STRING_COUNT;i++){
    char want[64], got[64]; specifiers(I18N_STRINGS[i].english,want,sizeof want);
    for(int l=0;l<I18N_PT_PT;l++){ specifiers(I18N_STRINGS[i].text[l],got,sizeof got);
      if(strcmp(want,got)){ printf("FAIL specifiers %s [%d]\n",I18N_STRINGS[i].english,l); fails++; } }
  }
  OK(strcmp(tr("Sunrise"),"Sunrise")==0);
  i18n_set_language(I18N_DE); OK(strcmp(tr("Sunrise"),"Sonnenaufgang")==0); OK(strcmp(tr("Not in the table"),"Not in the table")==0);
  day_records_format_day(20757,20759,buf,sizeof buf); OK(strcmp(buf,"31. Okt.")==0); OK(strcmp(i18n_numeric_date_format(true),"%d.%m.%y")==0);
  OK(strcmp(i18n_weekday(0),"So")==0&&strcmp(i18n_weekday(6),"Sa")==0&&strcmp(i18n_weekday(7),"So")==0);
  i18n_set_language(I18N_NL); OK(strcmp(tr("SW"),"ZW")==0);
  i18n_set_language(I18N_PT_BR); day_records_format_day(20000,20759,buf,sizeof buf); OK(strcmp(buf,"4 de out. de 2024")==0); OK(strcmp(tr("E"),"L")==0);
  i18n_set_language((i18n_lang_t)99); OK(i18n_language()==I18N_EN);
  // Wi-Fi reconnecting: at once at first, then ever less often, but never giving up.
  OK(retry_wifi_delay_ms(1)==0); OK(retry_wifi_delay_ms(RETRY_WIFI_QUICK)==0); OK(retry_wifi_delay_ms(RETRY_WIFI_QUICK+1)==5000);
  OK(retry_wifi_delay_ms(RETRY_WIFI_QUICK+2)==10000); OK(retry_wifi_delay_ms(RETRY_WIFI_QUICK+4)==40000);
  OK(retry_wifi_delay_ms(RETRY_WIFI_QUICK+5)==60000); OK(retry_wifi_delay_ms(4000000000u)==60000);
  // Repeating a lookup: never done is due at once; done is due after the interval.
  OK(retry_due(RETRY_NEVER,0,3600)); OK(retry_due(RETRY_NEVER,50,3600)); OK(!retry_due(0,0,3600));
  OK(!retry_due(100,3699,3600)); OK(retry_due(100,3700,3600));
  // Timestamps as SenseCAP, Open-Meteo and NWS write them, whatever this computer's time zone.
  OK(iso_time_utc("2024-10-04T21:45:30.123Z")==1728078330); OK(iso_time_utc("2024-10-04T21:45")==1728078300);
  OK(iso_time_utc("2024-10-04T14:45:30-07:00")==1728078330); OK(iso_time_utc("2024-02-29T00:00:00+00:00")==1709164800);
  OK(iso_time_utc("yesterday")==0); OK(iso_time_utc("2024-13-01T00:00Z")==0); OK(iso_time_utc(NULL)==0);
  printf(fails?"%d FAILED\n":"all passed\n",fails); return fails!=0;
}
