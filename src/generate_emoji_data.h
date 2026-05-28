#ifndef GENERATE_EMOJI_DATA_H
#define GENERATE_EMOJI_DATA_H

typedef struct
{
  short index;
  unsigned char r;
  unsigned char g;
  unsigned char b;
} EmojiData;

int generate_emoji_data();

#endif // GENERATE_EMOJI_DATA_H
