#ifndef IW_MARKINGS_H
#define IW_MARKINGS_H
#include <stdint.h>
#include <stdbool.h>
#include <stdlib.h>

// The extra colors live in PM_FORM. Paint the small expanded RGBA16
// pages when they arrive, so there are no additional meshes or UV sets.
// Alpha still belongs to the silhouette, including transparent fin tips.
static inline uint16_t pigment(int r,int g,int b) {
    return (uint16_t)(r<<11 | g<<6 | b<<1 | 1);
}

static inline int tone5(int x) {return x<0?0:x>31?31:x;}
static inline uint16_t pigment_mix(int r,int g,int b,int p,int q,int s,int t) {
    return pigment((r*(32-t)+p*t+16)>>5,(g*(32-t)+q*t+16)>>5,(b*(32-t)+s*t+16)>>5);
}

// GBC data/pokemon/palettes.asm, PinkanPalette and PinkanShinyPalette.
// Lay the two pigments on a luminance ramp. Keep glasses, pupils, teeth,
// specular points and outlines readable, including during a hit or blink.
static inline uint16_t pinkan_texel(uint16_t c,bool shiny) {
    if(!(c&1))return c;
    int r=c>>11,g=c>>6&31,b=c>>1&31;
    int light=(r*3+g*5+b*2+5)/10;
    int hi=r>g?r:g,lo=r<g?r:g;
    if(b>hi)hi=b;
    if(b<lo)lo=b;
    if(light<3 || (hi-lo<4 && (light<8 || light>24)))return c;
    // Retain saturated blue or red materials even at the dark end.
    int shade=light+(hi-light+1)/3;
    int red=shiny?31:28,green=shiny?5:9,blue=shiny?1:18;
    if(shade<12)return pigment_mix(3,1,4,red,green,blue,shade*8/3);
    int x=shiny?31:30,y=shiny?16:21,z=shiny?20:31;
    if(shade<24)return pigment_mix(red,green,blue,x,y,z,(shade-12)*8/3);
    return pigment_mix(x,y,z,31,30,31,(shade-24)*4);
}

// The Stadium fish is laid out in seven scale patches, a face, and
// separate trim. Project the scales onto a common head-to-tail axis.
// The face map contains the eye, which may be replaced at any tick.
enum { JUMP_BODY, JUMP_SHADOW, JUMP_WHITE, JUMP_SPOT };
static const uint8_t jump_width[]={32,32,32,0,0,0,16,0,0,16,16,16,0,0,16,0};
static const uint8_t jump_height[]={32,32,64,0,0,0,16,0,0,32,32,16,0,0,16,0};
static inline bool jump_patch(int mat) {
    return (unsigned)mat<sizeof(jump_width) && jump_width[mat];
}

// Evaluated by tools/jump_masks.c once per unique shape at build time.
static inline int jump_zone(int mat,int u,int v,unsigned form) {
    int x,y;
    switch(mat) {
    case 0:x=(u*47+16)/32;y=(v*42+16)/32;break;
    case 1:x=(u*47+16)/32;y=36+v;break;
    case 2:x=14+(u*22+11)/32;y=10+(v*27+11)/64;break;
    case 6:x=62;y=36;break; // narrow seams under the fins
    case 9:x=47+u*11/16;y=4+v;break;
    case 10:x=47+u*11/16;y=36+v;break;
    case 11:x=58+u*26/16;y=7+v*59/16;break;
    case 14:x=84+u*20/16;y=23+2*v;break;
    default:return JUMP_BODY;
    }
    int dark=0,white=0,ink=0;
    int d=x-60,h=y-23;
    int dot=d*d+h*h;
    int types=(int)form;
    if(types==1) {
        // Bone white ribs on an orange flank.
        white=x>=45 && ((y>=31 && y<=37) ||
           (x<81 && y>=13 && y<=54 && ((x+((y-34)*(y-34)>>6))%14)<5));
    } else if(types<=5) {
        bool patch=dot<125 || (x-79)*(x-79)+(y-44)*(y-44)<128 ||
            (x-44)*(x-44)+(y-45)*(y-45)<94 || (x>68 && y<14) ||
                   (x-26)*(x-26)+3*(y-11)*(y-11)<125;
        white=types==4?!patch:patch;
        if(types==3 && (x-73)*(x-73)+(y-29)*(y-29)<80){ink=1;white=0;}
        if(types==5){ink=patch;white=0;}
    } else if(types<=11) {
        switch(types%3) {
        case 0:white=y>28+x/6;break;
        case 1:white=y>33+x/6 || (x-45)*(x-45)+3*(y-22)*(y-22)<190;break;
        default:white=dot<90 || (x-68)*(x-68)+(y-42)*(y-42)<50 ||
                  (x-82)*(x-82)+(y-20)*(y-20)<44 || (x-45)*(x-45)+(y-14)*(y-14)<56;break;
        }
    } else if(types<=17) {
        int shape=(types-12)%3;
        if(types>=15 && shape<2)shape=1-shape;
        if(shape==0)dark=(abs(x-63)+abs(y-22)<16 || abs(x-79)+abs(y-42)<11);
        if(shape==1)white=(dot>22 && dot<100) || (x-76)*(x-76)+(y-17)*(y-17)<34 ||
                      (x-73)*(x-73)+(y-42)*(y-42)<66;
        if(shape==2)dark=(dot<165 || (x-80)*(x-80)+(y-43)*(y-43)<153 || (x>43 && y>49));
    } else if(types<=23) {
        int u1=(x+y/3+4)%19;
        switch(types%3) {
        case 0:dark=x>29 && ((y<42 && u1<12-y/4) || (y>38 && u1>23-y/5));break;
        case 1:dark=x>29 && ((x+abs(y-33)/2)%18)<7;break;
        case 2:dark=x>29 && ((x+y/4)%15)<5;break;
        }
    } else if(types<=27) {
        // Orange markings on a white fish, black on slate. The forehead
        // ends just above the eye, while a mask curls under the cheek.
        bool patch=x<44 && y<18+abs(x-32)/4;
        if(types&1)patch|=(x-26)*(x-26)+2*(y-22)*(y-22)<405;
        if(types<26)white=!patch;
        else ink=patch;
    } else {
        // The blue and violet forms share a wave crest. On Raindrops
        // the wave breaks up into beads of color against the white belly.
        int crest=(x+6)%36-18;
        int water=25+crest*crest/32;
        if(types&1) {
            int drip=(x+6)%25-12;
            int h=y-24-(x/25%2)*6;
            white=y>water-14 && drip*drip+h*h>41 && !(abs(drip)<3 && h<0);
        } else white=y>water;
    }
    return white?JUMP_WHITE:ink?JUMP_SPOT:dark?JUMP_SHADOW:JUMP_BODY;
}

static inline bool jump_eligible(uint16_t c,bool shiny) {
    int r=c>>11,g=c>>6&31,b=c>>1&31;
    return (c&1) && r>=7 && r>b+4 && (shiny || r>g+4);
}

// Zero keeps the original red scale. All translated colors are opaque.
static inline uint16_t jump_dye(int r,int zone,unsigned form,bool shiny) {
    // One light and one dark pigment per family, in the source order.
    static const uint8_t dye[][6]={
        {29,10,3,18,3,4},{31,18,24,23,7,15},{22,23,25,10,11,15},
        {24,15,29,13,5,20},{31,23,13,23,13,6},{23,16,9,12,7,4},
        {14,16,19,5,6,9},{14,23,31,4,10,23},{24,22,31,10,8,22},
        {25,24,0,16,16,0},
    };
    int group=shiny?9:form<9?0:form<24?1+(form-9)/3:form<26?0:form<28?6:form<30?7:8;
    const uint8_t *base=dye[group];
    // Calico Or/Gold's gold spots use the lighter of its two shiny colors.
    if(form==5 && shiny)zone=zone==JUMP_SPOT?JUMP_BODY:JUMP_SHADOW;
    int lift=r-(shiny?25:27);
    if(zone==JUMP_WHITE)return pigment(tone5(30+lift/2),tone5(30+lift/2),tone5(31+lift/3));
    if(zone==JUMP_SPOT) {
        if(form==5)return pigment(tone5(29+lift),tone5(25+lift),tone5(6+lift/2));
        return pigment(tone5(5+lift/3),tone5(5+lift/3),tone5(8+lift/3));
    }
    if(!group && zone==JUMP_BODY)return 0;
    if(zone==JUMP_SHADOW)base+=3;
    return pigment(tone5(base[0]+lift),tone5(base[1]+lift/2),tone5(base[2]+lift/2));
}

static inline uint16_t jump_texel(uint16_t c,int mat,int u,int v,unsigned form,bool shiny) {
    if(!form || form>31 || !jump_patch(mat) || !jump_eligible(c,shiny))return c;
    uint16_t paint=jump_dye(c>>11,jump_zone(mat,u,v,form),form,shiny);
    return paint?paint:c;
}
#endif
