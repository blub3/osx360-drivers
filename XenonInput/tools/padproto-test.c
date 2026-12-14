/*
 * padproto-test.c: checks padproto.h on any host. Build and run:
 *   cc -std=c99 -Wall -Wextra -o padproto-test padproto-test.c && ./padproto-test
 * Exit 0 when every check passes. The packets are written from the protocol facts in the study (section 3).
 */
#include <stdio.h>
#include "padproto.h"

static int fails = 0, checks = 0;
#define CHECK(c) do { checks++; if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

int main(void) {
  const uint8_t join[2] = {0x08, 0x80}, leave[2] = {0x08, 0x00}, headset_join[2] = {0x08, 0xC0};
  uint8_t rep[29] = {0x00, 0x01, 0x00, 0xF0, 0x00, 0x13};
  uint8_t info[29] = {0x00, 0x0F, 0x00, 0xF0};
  uint8_t status[29] = {0x00, 0x00, 0x00, 0x13};
  uint8_t led[12], odd[3] = {0x00, 0x05, 0x00};
  struct pad_state s, o;
  struct pad_seen z;
  char names[128];
  int i;

  CHECK(pad_classify(join, 2) == PAD_JOIN);
  CHECK(pad_classify(headset_join, 2) == PAD_JOIN);
  CHECK(pad_classify(leave, 2) == PAD_LEAVE);
  CHECK(pad_classify(join, 1) == PAD_SHORT);
  CHECK(pad_classify(info, 29) == PAD_INFO);
  CHECK(pad_classify(status, 29) == PAD_STATUS);
  CHECK(pad_classify(odd, 3) == PAD_OTHER);
  CHECK(pad_classify(rep, 29) == PAD_REPORT);
  CHECK(pad_classify(rep, 17) == PAD_SHORT);

  /* A report: A and up pressed, LT 255, RT 7, LX -32768, LY 32767, RX 1, RY -2 (little-endian). */
  rep[6] = 0x01; rep[7] = 0x10; rep[8] = 0xFF; rep[9] = 0x07;
  rep[10] = 0x00; rep[11] = 0x80; rep[12] = 0xFF; rep[13] = 0x7F;
  rep[14] = 0x01; rep[15] = 0x00; rep[16] = 0xFE; rep[17] = 0xFF;
  pad_decode(rep + 4, &s);
  CHECK(s.buttons == 0x0110);
  CHECK(s.lt == 255 && s.rt == 7);
  CHECK(s.lx == -32768 && s.ly == 32767 && s.rx == 1 && s.ry == -2);
  pad_button_names(s.buttons, names, sizeof names);
  CHECK(strcmp(names, "up a") == 0);
  pad_button_names(0, names, sizeof names);
  CHECK(strcmp(names, "-") == 0);
  pad_button_names(PAD_ALL_BUTTONS, names, sizeof names);
  CHECK(strcmp(names, "up down left right start back lstick rstick lb rb xbox a b x y") == 0);

  /* Every one of the 15 bits is a distinct named button; together they are PAD_ALL_BUTTONS. */
  {
    unsigned all = 0;
    for (i = 0; i < 15; i++) { CHECK((all & pad_buttons[i].bit) == 0); all |= pad_buttons[i].bit; }
    CHECK(all == PAD_ALL_BUTTONS);
  }

  pad_seen_init(&z);
  pad_seen_add(&z, &s);
  o = s; o.buttons = 0x2000; o.lt = 3; o.rt = 255; o.lx = 32767; o.ly = -32768; o.rx = -30000; o.ry = 30000;
  pad_seen_add(&z, &o);
  CHECK(z.buttons == 0x2110);
  CHECK(z.lt_max == 255 && z.rt_max == 255);
  CHECK(z.min[0] == -32768 && z.max[0] == 32767 && z.min[1] == -32768 && z.max[1] == 32767);
  CHECK(z.min[2] == -30000 && z.max[2] == 1 && z.min[3] == -2 && z.max[3] == 30000);

  o = s;
  CHECK(!pad_changed(&o, &s, 2048));
  o.lx = (int16_t)(s.lx + 2000);
  CHECK(!pad_changed(&o, &s, 2048));
  o.lx = (int16_t)(s.lx + 3000);
  CHECK(pad_changed(&o, &s, 2048));
  o = s; o.rt = 8;
  CHECK(pad_changed(&o, &s, 2048));

  for (i = 0; i < 4; i++) {
    CHECK(pad_led_command((unsigned)i, led) == 12);
    CHECK(led[0] == 0 && led[1] == 0 && led[2] == 0x08 && led[3] == 0x42 + i && led[4] == 0 && led[11] == 0);
  }
  CHECK(strcmp(pad_kind_name(PAD_INFO), "info") == 0);

  printf("padproto-test: %d checks, %d failed\n", checks, fails);
  return fails != 0;
}
