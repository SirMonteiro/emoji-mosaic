#include <dirent.h>
#include <cstdlib>
#include <cstdio>
#include <vector>
#include <string>
#include <cmath>
#include <sys/stat.h>

#include <stb/stb_image.h>
#include <stb/stb_image_write.h>

#include "generate_emoji_data.h"

#define EMOJI_SIZE 32 // Can be 32,72,128,512
#define MAX_IMAGES 4000

int generate_emoji_data()
{
  DIR *dp = opendir(("assets/noto-emoji/png/" + std::to_string(EMOJI_SIZE)).c_str());
  if (dp == nullptr)
  {
    std::perror(("opendir: assets/noto-emoji/png/" + std::to_string(EMOJI_SIZE)).c_str());
    return EXIT_FAILURE;
  }

  std::vector<std::string> files;
  struct dirent *entry;
  while ((entry = readdir(dp)))
  {
    char fullpath[288];
    std::snprintf(fullpath, sizeof(fullpath), "assets/noto-emoji/png/%d/%s", EMOJI_SIZE, entry->d_name);
    struct stat st;
    if (stat(fullpath, &st) == 0 && S_ISREG(st.st_mode))
    {
      files.emplace_back(entry->d_name);
      if (files.size() >= MAX_IMAGES) // Only process up to MAX_IMAGES
        break;
    }
  }
  closedir(dp);

  short imgCount = (short)files.size();
  if (imgCount == 0)
  {
    std::fprintf(stderr, "No images found in assets/noto-emoji/png/%d\n", EMOJI_SIZE);
    return EXIT_FAILURE;
  }

  EmojiData *entries = (EmojiData *)std::calloc(imgCount, sizeof(EmojiData));
  for (int i = 0; i < imgCount; ++i)
  {
    entries[i].index = i;
    entries[i].r = 0;
    entries[i].g = 0;
    entries[i].b = 0;
  }

  int cols = (int)std::ceil(std::sqrt(imgCount));
  int rows = (int)std::ceil((float)imgCount / cols);

  int width = cols * EMOJI_SIZE;
  int height = rows * EMOJI_SIZE;

  unsigned char *atlas_pixels = (unsigned char *)std::calloc((size_t)width * height * 4, 1);
  if (atlas_pixels == nullptr)
  {
    std::perror("Failed to allocate atlas pixels");
    std::free(entries);
    return EXIT_FAILURE;
  }

  for (int i = 0; i < imgCount; ++i)
  {
    int w, h, comp;
    char file_path[512];
    std::snprintf(file_path, sizeof(file_path), "assets/noto-emoji/png/%d/%s", EMOJI_SIZE, files[i].c_str());

    unsigned char *data = stbi_load(file_path, &w, &h, &comp, 4);
    if (data == nullptr)
    {
      std::perror(("Failed to load image: " + std::string(file_path)).c_str());
      continue;
    }

    long r_sum = 0;
    long g_sum = 0;
    long b_sum = 0;
    int visible_pixels = 0;

    // Calculate grid position
    int col = i % cols;
    int row = i / cols;
    int x_offset = col * EMOJI_SIZE;
    int y_offset = row * EMOJI_SIZE;

    for (int y = 0; y < h; y++)
    {
      for (int x = 0; x < w; x++)
      {
        long atlas_index = ((long)(y_offset + y) * width + x_offset + x) * 4;
        long data_index = ((long)y * w + x) * 4;

        unsigned char r = data[data_index];
        unsigned char g = data[data_index + 1];
        unsigned char b = data[data_index + 2];
        unsigned char a = data[data_index + 3];

        atlas_pixels[atlas_index] = r;
        atlas_pixels[atlas_index + 1] = g;
        atlas_pixels[atlas_index + 2] = b;
        atlas_pixels[atlas_index + 3] = a;

        if (a > 0)
        {
          r_sum += r;
          g_sum += g;
          b_sum += b;
          visible_pixels++;
        }
      }
    }
    if (visible_pixels > 0)
    {
      entries[i].r = (unsigned char)(r_sum / visible_pixels);
      entries[i].g = (unsigned char)(g_sum / visible_pixels);
      entries[i].b = (unsigned char)(b_sum / visible_pixels);
    }

    stbi_image_free(data);
  }

  if (!stbi_write_png("emoji_atlas.png", width, height, 4, atlas_pixels, width * 4))
  {
    std::fprintf(stderr, "Failed to write emoji atlas\n");
    std::free(atlas_pixels);
    std::free(entries);
    return EXIT_FAILURE;
  }

  FILE *bin_file = std::fopen("emoji_data.bin", "wb");
  if (bin_file == nullptr)
  {
    std::perror("fopen");
    std::free(atlas_pixels);
    std::free(entries);
    return EXIT_FAILURE;
  }
  std::fwrite(entries, sizeof(EmojiData), imgCount, bin_file);
  std::fclose(bin_file);

  std::free(atlas_pixels);
  std::free(entries);

  return EXIT_SUCCESS;
}
