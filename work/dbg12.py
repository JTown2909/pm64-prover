import sys; sys.path.insert(0, '@PM64_PROVER@/tools')
from pmcore import *
import numpy as np
R = Rec('ice')
lo, hi = 0x8010D180, 0x8010D1B0
for k in (224, 225, 226, 227, 243, 250, 362, 363, 364):
    a = np.frombuffer(R.image(k)[lo & 0x7FFFFF:hi & 0x7FFFFF], dtype='>u4')
    print(k, ' '.join('%08x' % x for x in a))
print({n: hex(JP[n]['addr']) for n in ['wPartnerNpcIndex', 'wPartnerCurrentScript', 'wCurrentPartnerId', 'wPartnerCurrentScriptID', 'D_8010CFE0', 'NextPartnerID', 'NextPartnerCommand', 'wPartner']})
