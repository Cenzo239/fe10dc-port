#!/usr/bin/env python3
"""Fetches the free fonts of the lettering (build_text_labels.py) into a folder. No font is in the repository:
the packages carry them (tools/*/package*, make_app.sh), pinned here by address and SHA-256.

usage: fetch_fonts.py OUTDIR [CACHE_DIR]
Needs curl (part of Windows 10 and later, macOS and every Linux).
"""
import hashlib
import io
import os
import subprocess
import sys
import tempfile
import zipfile

GUST = "https://www.gust.org.pl/projects/e-foundry/"
PINS = [
    # address, SHA-256, {file in the zip (None: the file itself): name}
    ("https://github.com/alerque/libertinus/releases/download/v7.040/Libertinus-7.040.zip",
     "2cce08507441d8ae7b835cfe51fb643ad5d9f6b44db4360c4e244f0e474a72f6",
     {"Libertinus-7.040/static/OTF/LibertinusSans-Bold.otf": "LibertinusSans-Bold.otf",
      "Libertinus-7.040/static/OTF/LibertinusSans-Italic.otf": "LibertinusSans-Italic.otf",
      "Libertinus-7.040/static/OTF/LibertinusSans-Regular.otf": "LibertinusSans-Regular.otf",
      "Libertinus-7.040/static/OTF/LibertinusSerif-Regular.otf": "LibertinusSerif-Regular.otf",
      "Libertinus-7.040/OFL.txt": "LibertinusSans-LICENSE.txt"}),
    (GUST + "tex-gyre/pagella/qpl2_501otf.zip",
     "e16078d19860d68a54bcaedc00e35c2a81b396cdc36842700f1d556f89cf8ef2",
     {"qpl2_501otf/texgyrepagella-bold.otf": "texgyrepagella-bold.otf",
      "qpl2_501otf/texgyrepagella-bolditalic.otf": "texgyrepagella-bolditalic.otf"}),
    (GUST + "tex-gyre/schola/qcs2.005otf.zip",
     "24063368bfdc1046439e290299157621a437294ecbb39a938d2ddb2afa3daaf8",
     {"texgyreschola-bold.otf": "texgyreschola-bold.otf",
      "texgyreschola-bolditalic.otf": "texgyreschola-bolditalic.otf"}),
    (GUST + "tex-gyre/chorus/qzc2.003otf.zip",
     "fbd905a504e6f86df9c38b42c6ed58681a10e6debae6afa6308bc031695cdbd8",
     {"texgyrechorus-mediumitalic.otf": "texgyrechorus-mediumitalic.otf"}),
    (GUST + "licenses/GUST-FONT-LICENSE.txt",
     "5eb61bb836bb1845ef668717cb15b382e997748ce2629e4388cc5e4c3fa4e433",
     {None: "texgyre-LICENSE.txt"}),
]


def main():
    out = sys.argv[1]
    tmp = None if len(sys.argv) > 2 else tempfile.TemporaryDirectory()
    cache = sys.argv[2] if len(sys.argv) > 2 else tmp.name
    for d in (out, cache):
        os.makedirs(d, exist_ok=True)
    for url, sha, files in PINS:
        if all(os.path.exists(os.path.join(out, n)) for n in files.values()):
            continue
        p = os.path.join(cache, url.rsplit("/", 1)[1])
        if not os.path.exists(p):
            subprocess.run(["curl", "-fsSL", "--retry", "3", "-o", p + ".part", url], check=True)
            os.replace(p + ".part", p)
        with open(p, "rb") as f:
            data = f.read()
        if hashlib.sha256(data).hexdigest() != sha:
            os.remove(p)
            sys.exit("error: SHA-256 of %s differs from the pinned one" % url)
        z = None if None in files else zipfile.ZipFile(io.BytesIO(data))
        for src, name in files.items():
            with open(os.path.join(out, name), "wb") as f:
                f.write(z.read(src) if z else data)
    print("fonts of the lettering -> " + out)


if __name__ == "__main__":
    main()
