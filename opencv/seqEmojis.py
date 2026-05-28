
import cv2
import numpy as np
from typing import Final
from argparse import ArgumentParser

def emoji_from_atlas(emojiAtlas, index, EMOJI_SIZE):
  emojiAtlas_w = emojiAtlas.shape[1]
  emojiAtlas_cols = emojiAtlas_w // EMOJI_SIZE
  if emojiAtlas_cols <= 0:
    print("Invalid atlas width or EMOJI_SIZE")
    return

  row = index // emojiAtlas_cols
  col = index % emojiAtlas_cols
  yStart = int(row * EMOJI_SIZE)
  xStart = int(col * EMOJI_SIZE)
  emojiSelectIMG = emojiAtlas[yStart:yStart + EMOJI_SIZE, xStart:xStart + EMOJI_SIZE]
  if emojiSelectIMG.size == 0:
    print("Selected emoji region is empty")
    return
  return emojiSelectIMG


def main():
  EMOJI_SIZE: Final = 32
  REGION_THRESHOLD: Final = 30

  parser = ArgumentParser(description='Emoji Mosaic Generator')
  parser.add_argument('--emoji-data', type=str, default="emoji_data.bin", help='Path to emoji metadata binary file')
  parser.add_argument('--target', type=str, default="target.jpg", help='Path to target image file')
  parser.add_argument('--emoji-atlas', type=str, default="emoji_atlas.png", help='Path to emoji atlas image file')

  emoji_dt = np.dtype([
    ('index', '<i2'),
    ('r', 'u1'),
    ('g', 'u1'),
    ('b', 'u1')
  ], align=True)
  records = np.fromfile(parser.parse_args().emoji_data, dtype=emoji_dt)
  print(f"Loaded {len(records)} emojis from metadata.")
  # RGB to BGR conversion for OpenCV compatibility
  recordsbgr = np.array(records[['b', 'g', 'r']].tolist(), dtype=np.float32)

  emojiAtlas = cv2.imread(parser.parse_args().emoji_atlas)
  if emojiAtlas is None:
    print("Failed to load emoji_atlas.png")
    return
  emojiAtlas_w = emojiAtlas.shape[1]
  if np.sqrt(len(records)) > emojiAtlas_w // EMOJI_SIZE:
    print("Warning: Emoji atlas may not contain enough emojis for the metadata provided.")

  target = cv2.imread(parser.parse_args().target)
  if target is None:
    print("Failed to load target image")
    return
  target_h, target_w = target.shape[:2]
  if target_h < EMOJI_SIZE * 32 or target_w < EMOJI_SIZE * 32:
    factor = max(EMOJI_SIZE * 32 // target_w, EMOJI_SIZE * 32 // target_h)
    print(f"Target image is too small (current size: {target_w}x{target_h}).")
    print(f"Upscaling target image by factor {factor:.2f} to meet minimum size requirements.")
    target = cv2.resize(target, (0,0) , fx=factor, fy=factor, interpolation=cv2.INTER_CUBIC)
    target_h, target_w = target.shape[:2]

  kernel_size = min(EMOJI_SIZE, target_h, target_w)
  print(f"Using kernel size: {kernel_size}")

  # Iterate in steps of kernel_size but ensure the final row/column are covered
  for y in range(0, target_h, kernel_size):
    for x in range(0, target_w, kernel_size):
      h = min(kernel_size, target_h - y)
      w = min(kernel_size, target_w - x)
      target_region = target[y:y + h, x:x + w]
      region_mean, region_stddev = cv2.meanStdDev(target_region)
      region_mean = region_mean.flatten()
      region_stddev = np.mean(region_stddev)

      if region_stddev > REGION_THRESHOLD:
        # separate in 4 quadrants and process each one
        for qy in range(2):
          for qx in range(2):
            qh = h // 2
            qw = w // 2
            qy_start = y + qy * qh
            qx_start = x + qx * qw
            target_region_q = target[qy_start:qy_start + qh, qx_start:qx_start + qw]
            region_mean_q, region_stddev_q = cv2.meanStdDev(target_region_q)
            region_mean_q = region_mean_q.flatten()
            region_stddev_q = np.mean(region_stddev_q)
            target[y + qy * qh:y + (qy + 1) * qh, x + qx * qw:x + (qx + 1) * qw] = cv2.resize(
              emoji_from_atlas(emojiAtlas, np.argmin(np.linalg.norm(recordsbgr - region_mean_q, axis=1)), EMOJI_SIZE),
              (qw, qh)
            )
      else:
        # Find closest emoji by color and resize it to the actual tile size (w, h)
        calculated = np.argmin(np.linalg.norm(recordsbgr - region_mean, axis=1))
        emojiSelectIMG = emoji_from_atlas(emojiAtlas, calculated, EMOJI_SIZE)
        target[y:y + h, x:x + w] = cv2.resize(emojiSelectIMG, (w, h))

  cv2.namedWindow('Emoji Mosaic', cv2.WINDOW_NORMAL)
  cv2.imshow('Emoji Mosaic', target)
  while True:
    if cv2.waitKey(1) & 0xFF == ord('q'):
      break
  cv2.destroyAllWindows()


if __name__ == '__main__':
  main()
