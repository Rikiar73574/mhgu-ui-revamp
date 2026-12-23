"""Repackage the manual release for MHGU Mod Updater."""
from hashlib import sha256
from pathlib import Path
from zipfile import ZIP_DEFLATED, ZipFile


def package(dist):
    root = 'UI-Native-Rework/'
    with ZipFile(dist / 'UI-Revamp.zip') as source, ZipFile(
        dist / 'UI-Revamp-updater.zip', 'w', compression=ZIP_DEFLATED
    ) as target:
        sums = []
        for entry in source.infolist():
            if entry.is_dir():
                continue
            if not entry.filename.startswith(root):
                raise ValueError(f'Unexpected path: {entry.filename}')
            path = entry.filename[len(root):]
            data = source.read(entry)
            target.writestr(path, data)
            sums.append(f'{sha256(data).hexdigest()}  {path}\n')
        target.writestr('SHA256SUMS', ''.join(sums))


if __name__ == '__main__':
    package(Path('dist'))
