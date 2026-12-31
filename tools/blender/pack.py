"""Makes io_bloody_roar_3.zip out of the folder next to it, for "Install from Disk" in Blender."""
import zipfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
with zipfile.ZipFile(HERE / 'io_bloody_roar_3.zip', 'w', zipfile.ZIP_DEFLATED) as z:
    for f in sorted((HERE / 'io_bloody_roar_3').iterdir()):
        if f.suffix in ('.py', '.toml'):
            z.write(f, f.name)
print(HERE / 'io_bloody_roar_3.zip')
