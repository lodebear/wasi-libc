#include "test.h"
#include <errno.h>
#include <iconv.h>
#include <string.h>

static void check(const char *to, const char *from, char *text, size_t prefix) {
  iconv_t cd = iconv_open(to, from);
  if (cd == (iconv_t)-1) {
    t_error("cannot open %s to %s\n", from, to);
    return;
  }

  char buf[16] = {0}, *out = buf, *in = text;
  size_t left = strlen(text), room = sizeof buf;
  errno = 0;
  if (iconv(cd, &in, &left, &out, &room) != (size_t)-1 || errno != EILSEQ ||
      in != text + prefix || left != strlen(text) - prefix ||
      out != buf + prefix || room != sizeof buf - prefix ||
      memcmp(buf, text, prefix) || buf[prefix] != 0)
    t_error("%s to %s did not stop at the unrepresentable character\n", from,
            to);
  iconv_close(cd);
}

int main(void) {
  // Keep the literal asterisk, stop at the euro sign, leave the suffix.
  check("ASCII", "UTF-8", "a*\xe2\x82\xacz", 2);
  check("ISO-8859-2", "UTF-8", "a*\xe2\x82\xacz", 2);
  check("EUC-JP", "UTF-8", "a*\xf0\x9f\x98\x80z", 2);
  check("UCS-2", "UTF-8", "\xf0\x9f\x98\x80", 0);
  // One Big5 input character expands to two code points. Only the first
  // fits Latin-1, so even that first byte must stay out of the output.
  check("ISO-8859-1", "BIG5-HKSCS", "\x88\x62", 0);
  return t_status;
}
