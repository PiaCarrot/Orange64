"""Build all regional, alternate and later 3D battle models in a single bank.

The same content is read by battle, the 3D summary and the catalogue. The
party icons remain independent. Reduce only working copies of the sources.
"""
import os
import sys
from pathlib import Path
from struct import unpack_from

ROOT=Path(__file__).resolve().parents[1]
if (ROOT/'.sdk/mesh').is_dir():
    sys.path.append(str(ROOT/'.sdk/mesh'))
os.environ.setdefault('OPENBLAS_NUM_THREADS','1')

import variant_models as vm
import appliance_models
import branch_models
import island_models
import reef_models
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
