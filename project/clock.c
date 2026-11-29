#include "clock.h"

/* timestamp of a tick: start + tick seconds */
time_t clock_stamp(time_t start, long tick) {
   return start + tick;

}

int clock_format(time_t t, char *buf, size_t n) {

   if (buf == NULL || n < CLOCK_BUF_SIZE) {
      return 0;
   }

   struct tm *tm = gmtime(&t);

   if (tm == NULL) {
      return 0;
   }

   if (strftime(buf, n, "%Y-%m-%d %H:%M:%S", tm) == 0) {
      return 0;
   }

   return 1;
}
