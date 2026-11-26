from PIL import Image
from pathlib import Path

inp_file = Path(input('Input File: ').strip().strip('"'))
img = Image.open(inp_file).convert('RGBA')

inp_color = input('Color (hex): ').strip().lstrip('#').upper()

# Convert hex to RGB
color = tuple(int(inp_color[i:i+2], 16) for i in (0, 2, 4))

# Preserve transparency
r, g, b, alpha = img.split()
new_img = Image.new('RGBA', img.size, color + (255,))
new_img.putalpha(alpha)

# Save as ICO with 16, 24 and 32 px versions (like the other icons).
# Don't shrink beforehand: the ICO writer creates each size from the full-resolution image,
# and skips sizes larger than the image.
out_file = inp_file.with_name(f'{inp_file.stem}_#{inp_color}.ico')
new_img.save(out_file, format='ICO', sizes=[(16, 16), (24, 24), (32, 32)])

print(f'Saved as: {out_file}')