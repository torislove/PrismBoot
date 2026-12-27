import sys
sys.path.insert(0,'.')
from direct import OPT, parse, reorder
raw=r"""BootCurrent: 0004
BootOrder: 0004,0000,0007
BootNext: 0008
Boot0008* PrismBoot HD(1,GPT,disk,0,1)/\EFI\PrismBootTest\Prism.efi"""
order,current,pending,key=parse(raw,'disk')
assert current=='0004' and key==pending=='0008'
assert parse(raw,'other')[3] is None
assert reorder(order,key,True)==['0008']+order
assert reorder(reorder(order,key,True),key,False)==order
assert OPT.name > 'zz-prism-theme.cfg' and OPT.name > 'zz-prism-policy.cfg', OPT.name
try: reorder([key],key,False)
except RuntimeError: pass
else: raise AssertionError()
print('Direct boot policy checks passed')
