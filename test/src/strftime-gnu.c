#define _GNU_SOURCE
#include "test.h"
#include <string.h>
#include <time.h>

static void check(int hour, const char *format, const char *want) {
  struct tm tm = {.tm_year = 123,
                  .tm_mon = 0,
                  .tm_mday = 2,
                  .tm_wday = 1,
                  .tm_hour = hour,
                  .tm_zone = "TestZone"};
  char buf[80];
  size_t len = strlen(want);
  if (strftime(buf, len + 1, format, &tm) != len || strcmp(buf, want))
    t_error("expected %s for %s at hour %d\n", want, format, hour);
  if (strftime(buf, len, format, &tm) != 0)
    t_error("expected failure for %s in a short buffer\n", format);
}

int main(void) {
  check(0, "%k|%l|%P", " 0|12|am");
  check(12, "%k|%l|%P", "12|12|pm");
  check(13, "%k|%l|%P|%p", "13| 1|pm|PM");
  check(7, "%0k|%-l|%_k|%#Y|%^-k|%0^l", "07|7| 7|2023|7|07");
  check(7, "%^A|%#a|%^h|%#B|%B", "MONDAY|MON|JAN|JANUARY|January");
  check(7, "%^p|%#p|%^P|%#Z|%^Z", "AM|am|am|testzone|TESTZONE");
  check(7, "%^c", "MON JAN  2 07:00:00 2023");
  return t_status;
}
