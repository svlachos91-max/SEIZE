#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""docs/midi as one file that opens without a server: make_page.py OUT.html"""
import sys
from pathlib import Path
import re
D = str(Path(__file__).resolve().parents[1] / 'docs/midi') + '/'
s=open(D+'index.html').read()
r=lambda f:re.sub(r'\nexport \{[^}]*\};','',re.sub(r'import \{[^}]*\} from "[^"]*";\n','',open(D+f).read()))
j=r('insts.js')+r('voicewasm.js')+r('statewasm.js')+r('state.js').replace('const hex =','const hexOf =').replace(': hex(',': hexOf(')+r('song.js')
s=re.sub(r'import \{[^}]*\} from "./insts.js";\n','',s);s=re.sub(r'import \{[^}]*\} from "./(voicewasm|state).js";\n','',s)
s=re.sub(r'import \{[^}]*\} from "./song.js";',lambda m:j,s)
open(sys.argv[1], 'w').write(s)
