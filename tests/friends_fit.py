"""Check the new trainers at both detail levels against the cartridge motion bank."""
import re
import numpy as np
from wardrobe_fit import ROOT, poses, skin, crosses, mesh_batches, expand_coach
from characters.cast import Model
from characters.coach_friends import trousers
from characters.coach_namba import leg as namba_leg
from characters.coach_wardrobe import KITS, LOCAL_KITS


def verify():
    bank=(ROOT/'filesystem/coaches.bin').read_bytes()
    directory=(ROOT/'src/coaches.inc').read_text()
    close={int(pos):(int(n),int(packed)) for pos,n,packed in
           re.findall(r'    \{(\d+),(\d+),(\d+),\d+,\d+\}, // ',directory)}
    wide=re.findall(r'    \{(\d+),(\d+),(\d+),(\d+)\}, // (\w+)',directory)
    panels={'Namba':(LOCAL_KITS['NAMBA'],(.797,.66,.391)),
            'Looker':(KITS[77],(.797,.66,.411,.391)),
            'Yellow':(KITS[82],(.797,.661,.451,.416)),
            'Tracey':(KITS[70],(.728,.781)),
            'Mateo':(LOCAL_KITS['MATEO'],(.785,.649,.498,.477))}
    frames=list(poses())
    for offset,pos,n,packed,name in wide:
        if name not in panels:continue
        kit,rings=panels.pop(name)
        # Reconstruct only the positions and weights of the legs. A distance
        # collapse always retains one endpoint but can borrow another color.
        lower=Model()
        for s in (-1,1):
            if name=='Namba':namba_leg(lower,s)
            else:trousers(lower,kit,s,name)
        limb={v[:4] for tri in lower.faces[0] for v in tri}
        y=np.rint(2048*np.array(rings)).astype(int)
        off=int(offset)
        for detail,start,size,count in [('close',off,*close[off]),('wide',int(pos),int(n),int(packed))]:
            mesh=mesh_batches(expand_coach(bank[start:start+count],size))
            triangles=np.asarray(mesh[0])
            panels_mask=np.isin(triangles[:,:,1],y).all(axis=1)
            legs_mask=[all(v[:4] in limb for v in tri) for tri in mesh[0]]
            cloth=triangles[panels_mask]
            legs=triangles[legs_mask]
            assert len(cloth) and len(legs),(name,detail)
            for clip,mats in frames:
                assert not crosses(skin(cloth,mats),skin(legs,mats)),(name,detail,clip)
        print(name, 'checked at both detail levels across',len(frames),'poses.')
    assert not panels,panels


if __name__=='__main__':
    verify()
