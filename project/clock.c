#include <string.h>   /* strcpy */
#include "clock.h"

/* timestamp of a tick: start + tick seconds */
time_t clock_stamp(time_t start, long tick) {
   return start + tick;

}

int clock_format(time_t t, char *buf, size_t n) {

   if (buf == NULL || n < CLOCK_BUF_SIZE) {
      return 0;
   }

   // from here on buf is big enough: if anything fails, it says so in buf
   // (this line and CLOCK_BAD by Claude, 12-04)
   // instead of holding whatever was there before
   strcpy(buf, CLOCK_BAD);

   struct tm *tm = gmtime(&t);

   if (tm == NULL) {
      return 0;
   }

   if (strftime(buf, n, "%Y-%m-%d %H:%M:%S", tm) == 0) {
      // it didn't fit (year 10000 has 5 digits). strftime may have written
      // part of it already, so put the placeholder back
      strcpy(buf, CLOCK_BAD);
      return 0;
   }

   return 1;
}
