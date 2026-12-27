// An enamel hopper, food chute and low feeding dish. Use the same silhouette
// for the two machines so the effect of switching islands is easy to spot.
static void feeder_model(float x,float z,float d2) {
    static const Color blocks[]={0x5f707a,0x81f344,0xff5526,0x53dbff,
                                 0xffdf23,0xff64ad,0xe09651};
    static const unsigned light[]={248,237,200,178,167,201,228,254};
    Color food=blocks[game->feeder];
    float v=z-.16f;
    disc(x,.026f,z,.786f,.729f,0x5c5b40);
    box(x-.465f,-.12f,v-.391f,.93f,.366f,.782f,0x476178);
    box(x-.363f,.226f,v-.356f,.726f,.612f,.712f,0xc7e1df);
    // Broad, clipped corners. Keep the openings facing the path south.
    for(int i=0;i<8;i++) {
        int j=(i+1)&7;
        float a=x+dx[i]*.549f,b=x+dx[j]*.549f;
        float c=v+dz[i]*.499f,e=v+dz[j]*.499f;
        unsigned k=light[i];
        gradient(P(a,1.271f,c),P(b,1.271f,e),
                 P(x+dx[j]*.424f,.724f,v+dz[j]*.406f),
                 P(x+dx[i]*.424f,.724f,v+dz[i]*.406f),
                 shade(0xfff9d7,k),shade(0xc9c4a6,k));
        gradient(P(x+dx[i]*.359f,1.52f,v+dz[i]*.32f),
                 P(x+dx[j]*.359f,1.52f,v+dz[j]*.32f),
                 P(b,1.271f,e),P(a,1.271f,c),
                 shade(0xff7340,k),shade(0xd1222d,k));
    }
    disc(x,1.52f,v,.359f,.32f,0xff8762);
    if(d2>22*22)return;
    disc(x,1.539f,v,.206f,.19f,0x33475c);
    disc(x,1.557f,v,.145f,.127f,0xfff7dd);
    float f=v+.371f;
    if(eye_z>f) {
        wall(x-.275f,.274f,f,.55f,.458f,0x2b3549);
        wall(x-.194f,.296f,f+.018f,.388f,.325f,0x0f1f35);
        wall(x-.22f,.643f,f+.024f,.44f,.05f,food);
    }
    box(x-.447f,.119f,f-.07f,.894f,.128f,.574f,0xbd2e32);
    floor_rect(x-.361f,.256f,f,.722f,.432f,0x451f2b);
    for(int k=-1;k<=1;k+=2)box(x-.04f+k*.407f,.24f,f-.061f,.08f,.132f,.56f,0xff5949);
    box(x-.446f,.239f,f+.419f,.892f,.094f,.092f,0xff754a);
    if(game->feeder) {
        box(x-.158f,.257f,f+.061f,.316f,.303f,.312f,food);
        floor_rect(x-.132f,.576f,f+.094f,.17f,.047f,0xfff6b3);
    }
    // Dark band and push button wrap around the canister, clear of the seams.
    if(d2>14*14)return;
    for(int i=0;i<8;i++) {
        int j=(i+1)&7;
        quad(P(x+dx[i]*.563f,1.308f,v+dz[i]*.513f),
             P(x+dx[j]*.563f,1.308f,v+dz[j]*.513f),
             P(x+dx[j]*.551f,1.211f,v+dz[j]*.501f),
             P(x+dx[i]*.551f,1.211f,v+dz[i]*.501f),0x293046);
    }
    if(eye_z>v+.5f) {
        for(int i=0;i<8;i++) {
            int j=(i+1)&7;
            Pt a=P(x+dx[i]*.151f,1.252f+dz[i]*.151f,v+.53f);
            Pt b=P(x+dx[j]*.151f,1.252f+dz[j]*.151f,v+.53f);
            Pt c=P(x+dx[j]*.091f,1.252f+dz[j]*.091f,v+.54f);
            Pt d=P(x+dx[i]*.091f,1.252f+dz[i]*.091f,v+.54f);
            quad(a,b,c,d,0x212539);
            tri(c,d,P(x,1.252f,v+.56f),0xfff4d6);
        }
    }
}
