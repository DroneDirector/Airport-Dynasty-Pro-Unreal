# Unpacks MetaHuman outfit packages (.mhpkg, from Fab) onto F: at the game paths their manifest names, so a junction
# Content/<top> -> F:/ADP-Outfits/<top> mounts them where the uassets expect to live (/Game/Outfits/..., /Game/outfit_67/...).
# Inside a package the files sit under other folder names; the n-th asset in the zip is the n-th package in the
# manifest's dependentPackages (checked by name, a mismatch stops that package).
# Usage: python -I Tools/unpack_mhpkg.py F:/ADP-Outfits pkg1.mhpkg [pkg2.mhpkg ...]
import json, os, sys, zipfile


def unpack_one(z, prefix, out):
    """One outfit: its Manifest.json and FileList.json sit in `prefix` (the zip root, or a folder in a bundle)."""
    names = z.namelist()
    man = json.loads(z.read(prefix + 'Manifest.json'))
    deps = man['dependentPackages']
    if prefix + 'FileList.json' in names:
        files = [prefix + f['path'] for f in json.loads(z.read(prefix + 'FileList.json'))['files']]
    else:
        files = [n for n in names if n.startswith(prefix)]
    stems = []
    for n in files:
        stem, ext = os.path.splitext(n)
        if ext in ('.uasset', '.umap') and stem not in stems:
            stems.append(stem)
    if len(stems) != len(deps):
        return '%s: %d assets but %d packages in the manifest, skipped' % (prefix or 'root', len(stems), len(deps))
    where = {}
    for stem, dep in zip(stems, deps):
        if os.path.basename(stem).lower() != dep.rsplit('/', 1)[1].lower():
            return '%s: %s does not match %s, skipped' % (prefix or 'root', stem, dep)
        where[stem] = dep[len('/Game/'):]
    count = 0
    for n in names:
        stem, ext = os.path.splitext(n)
        if stem not in where:
            continue
        dst = os.path.join(out, where[stem] + ext)
        os.makedirs(os.path.dirname(dst), exist_ok=True)
        with z.open(n) as src, open(dst, 'wb') as f:
            while True:
                b = src.read(1 << 22)
                if not b:
                    break
                f.write(b)
        count += 1
    return '%d files -> %s' % (count, man['assetData']['objectPath'].split('.')[0])


def unpack(pkg, out):
    z = zipfile.ZipFile(pkg)
    subs = sorted(n[:-len('Manifest.json')] for n in z.namelist() if n.endswith('/Manifest.json'))
    parts = subs if subs else ['']   # a bundle holds one folder per outfit, each with its own manifest
    return '\n'.join('%s: %s' % (os.path.basename(pkg), unpack_one(z, pre, out)) for pre in parts)


if __name__ == '__main__':
    out = sys.argv[1]
    for p in sys.argv[2:]:
        print(unpack(p, out))
