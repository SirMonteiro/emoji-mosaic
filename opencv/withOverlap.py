
import cv2
import numpy as np
from typing import Final
from argparse import ArgumentParser

def paste_with_alpha(dst_bgr: np.ndarray, src: np.ndarray, x: int, y: int) -> None:
  """Paste src onto dst at (x,y), respecting src alpha if present.

  dst_bgr must be HxWx3. src can be HxWx3 (BGR) or HxWx4 (BGRA).
  """
  h, w = src.shape[:2]
  roi = dst_bgr[y:y + h, x:x + w]
  # If the roi is empty (paste position outside image), do nothing.
  if roi.size == 0:
    return

  # If src has an alpha channel (BGRA), blend using its alpha mask.
  if src.ndim == 3 and src.shape[2] == 4:
    src_rgb = src[:, :, :3].astype(np.float32)
    alpha = (src[:, :, 3:4].astype(np.float32)) / 255.0
    dst_rgb = roi.astype(np.float32)
    blended = src_rgb * alpha + dst_rgb * (1.0 - alpha)
    roi[:] = blended.astype(np.uint8)
  else:
    # No alpha channel: copy BGR channels directly (ignoring any extra channels).
    roi[:] = src[:, :, :3]


def emoji_from_atlas(emojiAtlas: np.ndarray, index: int, EMOJI_SIZE: int) -> np.ndarray:
  """Select a single emoji tile from an emoji atlas image.

  The atlas is expected to be a grid of square tiles, each of size
  `EMOJI_SIZE` x `EMOJI_SIZE`. The `index` selects a tile by row-major order.

  Returns the tile as an image (may include an alpha channel if the atlas
  contains one). On error, `None` is returned.
  """
  emojiAtlas_w = emojiAtlas.shape[1]
  emojiAtlas_cols = emojiAtlas_w // EMOJI_SIZE
  if emojiAtlas_cols <= 0:
    print("Invalid atlas width or EMOJI_SIZE")
    return

  # Compute row/col in the atlas grid and slice out the tile.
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
  """Command-line entrypoint: construct an emoji mosaic from a target image.

  The CLI accepts three optional arguments:
    --emoji-data   : binary file with emoji RGB metadata (default: emoji_data.bin)
    --target       : path to the target image (default: target.jpg)
    --emoji-atlas  : emoji atlas image containing tiles (default: emoji_atlas.png)
  """

  EMOJI_SIZE: Final = 32
  REGION_THRESHOLD: Final = 25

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

  emojiAtlas = cv2.imread(parser.parse_args().emoji_atlas, cv2.IMREAD_UNCHANGED)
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

  # target = cv2.convertScaleAbs(target, alpha=1.15, beta=50)
  original_h, original_w = target.shape[:2]
  resultIMG = np.zeros_like(target)

  target = cv2.resize(target, (original_w * 2, original_h * 2), interpolation=cv2.INTER_CUBIC)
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
      region_mean = region_mean.flatten()[:3]
      region_stddev = np.mean(region_stddev[:3])

      # Find the emoji whose average color is nearest to the region mean.
      nearest_emoji_index = np.argmin(np.linalg.norm(recordsbgr - region_mean, axis=1))
      nearest_emoji = emoji_from_atlas(emojiAtlas, nearest_emoji_index, EMOJI_SIZE)
      if region_stddev < REGION_THRESHOLD:
        w = w // 2
        h = h // 2

      y2 = y // 2
      x2 = x // 2
      if y2 + h > original_h:
        y2 = original_h - h
      if x2 + w > original_w:
        x2 = original_w - w
      paste_with_alpha(resultIMG, cv2.resize(nearest_emoji, (w, h)), x2, y2)

  cv2.namedWindow('Emoji Mosaic', cv2.WINDOW_NORMAL)
  cv2.imshow('Emoji Mosaic', resultIMG)
  while True:
    if cv2.waitKey(1) & 0xFF == ord('q'):
      break
  cv2.destroyAllWindows()


if __name__ == '__main__':
  main()
