import mfa,sys
mfa.load(sys.argv[1])
from mfa import *

from decode import scene
for f in [0,1,3,12,21]:
 sc=scene(f)
 print(f,'fade',sc['fadein'],sc['fadeout'])
 for d in sc['objects'].values():
  if d['id'] in [15,16,178,190,284,373]:print(d['id'],d['name'],d['initial'],d['low'],d['high'],d['global_obj'])
