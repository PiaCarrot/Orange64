"""Bake Orange's two self-hug keys against her field skeleton."""
import argparse
import numpy as np
from rig import BASE, pose, pose_arm, JOINT


def keys(folded):
    arms=pose('Breathing',0.)
    for s in (-1,1):
        # Bring both forearms in front of the backpack straps before
        # crossing them. Orange's right forearm lies above the other.
        top=s<0
        if folded:
            wrist=np.array([(-.058 if top else -.070)*s,1.211 if top else 1.162,.318 if top else .228])
            tip=wrist+[-.103*s,.032 if top else .058,-.111 if top else -.084]
            shrug=np.array([(-.018 if top else -.037)*s,.006 if top else -.002,.088 if top else .061])
            pole=np.array([.31*s,-1.,.067])
        else:
            wrist=np.array([.167*s,1.044 if top else .963,.282 if top else .235])
            tip=wrist+[-.091*s,.068,.056]
            shrug=np.array([-.007*s,.014,.024])
            pole=np.array([.68*s,-1.,.34])
        pose_arm(arms,1,s,'ball',(wrist,tip,shrug,pole))
    return arms[JOINT['Shoulder.R']:JOINT['Hand.L']+1]


def build():
    lines=['// tools/cold_pose.py. Chest-relative keys in Q14 and Q12.']
    for label,folded in [('cold_reach',False),('cold_hug',True)]:
        lines.append('static const Key '+label+'[]={')
        for q,p in keys(folded):
            def seq(values,scale):
                return ','.join(str(round(float(v)*scale)) for v in values)
            lines.append('    {{%s},{%s},0},'%(seq(q,16384),seq(p,4096)))
        lines.append('};')
    return ('\n'.join(lines)+'\n').encode('ascii')


if __name__=='__main__':
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--check',action='store_true')
    target=BASE/'src'/'cold_pose.inc'
    data=build()
    if ap.parse_args().check:
        assert target.read_bytes()==data,target
    else:
        target.write_bytes(data)
