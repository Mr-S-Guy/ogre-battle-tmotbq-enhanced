// Include after video/ppu.c in headless harness; invoke after run_frame().
// TSV fields: label frame code side handler tm ts bg2 obsel sprite x y w h tile attr center margin edge joins pointer.
// "joins" is number of adjacent nontransparent pixel pairs spanning x = -1|0 or 255|256.
// Returns 0 outside combat, 1 clear, 2+ if any sprite touches edge or enters margin.
static int inspect_combat_objs(FILE *out, const char *label, int frame) {
    if(!combat_layout() || (inidisp&0x80) || !(inidisp&15) || !((tm|ts)&16))return 0;
    const uint8_t *s=oam;
    int sz=obsel>>5,seen=1;
    for(int i=0;i<128;i++){
        int hi=(s[0x200+(i>>2)] >> ((i&3)*2))&3;
        int w=obj_w[sz][hi>>1], h=obj_h[sz][hi>>1];
        int x=s[4*i]|((hi&1)<<8);if(x>=384)x-=512;
        int y=s[4*i+1],tile=s[4*i+2], attr=s[4*i+3];
        if(x>0&&x+w<256)continue;
        if(y>=224 && y+h<=256)continue;
        uint16_t tb=((obsel&7)<<13)+((attr&1)?((((obsel>>3)&3)+1)<<12):0);
        int center=0,margin=0,edge=0,joins=0;
        for(int j=0;j<h;j++){
            int dy=(attr&128)?h-1-j:j;if(((y+j)&255)>=224)continue;
            int last=0;
            for(int k=0;k<w;k++){
                int fx=(attr&64)?w-1-k:k;
                int t=((((tile>>4)+(dy>>3))&15)<<4)|(((tile&15)+(fx>>3))&15);
                int c=decode_px((tb+16*t)&0x7fff,4,fx&7,dy&7);
                int px=x+k;
                if(c){
                    if((unsigned)px<256)center++;else margin++;
                    if(px==0||px==255)edge++;
                    if((px==0||px==256)&&last)joins++;
                }
                last=c;
            }
        }
        if(!margin&&!edge)continue;
        seen++;
        if(out)fprintf(out,"%s\t%d\t%02x\t%02x\t%02x\t%02x\t%02x\t%02x\t%02x\t%d\t%d\t%d\t%d\t%d\t%02x\t%02x\t%d\t%d\t%d\t%d\t%d\n",
            label,frame,ram8(0xf93a),ram8(0xf934),ram8(0x1d11),tm,ts,bgsc[1],obsel,i,x,y,w,h,tile,attr,center,margin,edge,joins,
            pointer_kind(i,tile,attr,0));
    }
    return seen;
}
