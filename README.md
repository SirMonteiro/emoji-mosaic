# Emoji mosaic generator

Think this like an ASCII art generator, but instead of using characters, it uses emojis. The result is a mosaic of emojis that resembles the original image.

## Building

Pre-requisites for building the project in arch-based Linux distributions:

```sh
sudo pacman -S glfw base-devel cmake mesa stb
```

```sh
git clone https://github.com/sirmonteiro/emoji-mosaic.git
cd emoji-mosaic
git submodule update --init --depth 1
make -j`nproc`
```

## Usage

For generate the emoji data, you can use the following command:
```sh
./bin/emoji-mosaic --generate-emoji-data
```

To use OpenCV version you need to create a virtual environment and install the dependencies:
```sh
cd opencv
python -m venv .venv
source .venv/bin/activate
pip install -r requirements.txt
```

Then you can run the following command to generate the mosaic:
```sh
python seqEmoji.py --target path/to/image.jpg
python withOverlap.py --target path/to/image.jpg
```
