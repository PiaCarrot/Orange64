"""Build all regional, alternate and later 3D battle models in a single bank.

The same content is read by battle, the 3D summary and the catalogue. The
party icons remain independent. Reduce only working copies of the sources.
"""
import os
from struct import unpack_from
from library import use_sdk_packages

use_sdk_packages('mesh')
os.environ.setdefault('OPENBLAS_NUM_THREADS','1')

import variant_models as vm
from creatures import appliance_models
from creatures import branch_models
from creatures import island_models
from creatures import reef_models
import region_models
import regional_evos

BUILDERS=(appliance_models,branch_models,island_models,reef_models,region_models,regional_evos)
EXTRA={i:module.encode for module in BUILDERS for i in module.PRIMARY}
PRIMARY=tuple(sorted((*vm.PRIMARY,*EXTRA)))
assert len(EXTRA)==sum(len(m.PRIMARY) for m in BUILDERS)==41
assert len(set(PRIMARY))==len(PRIMARY)==142 and not set(PRIMARY)&vm.REUSE.keys()


def encode(i,cache,force=False):
    rec=EXTRA[i](i) if i in EXTRA else vm.cache_record(i,cache,force)
    key,n,length,mesh,page=unpack_from('>HHIII',rec)
    if not (i==key and n>=2 and length+16==len(rec) and mesh+page<=vm.sm.SLOT_BYTES):
        raise ValueError(f'Invalid actor record {i} ({length}, {mesh}, {page})')
    return rec


def generate(cache,force=False):
    return vm.pack((encode(i,cache,force) for i in PRIMARY),PRIMARY)


if __name__=='__main__':
    vm.main()
