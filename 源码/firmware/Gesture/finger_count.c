#include "finger_count.h"
#include <string.h>
static uint8_t hand[4096];
static unsigned d2(unsigned p,unsigned cx,unsigned cy){int x=(int)(p&63)-(int)cx,y=(int)(p>>6)-(int)cy;return (unsigned)(x*x+y*y);}
static int forward(unsigned p,unsigned cx,unsigned cy,unsigned wrist){
    if(wrist==0)return (int)cy-(int)(p>>6);
    if(wrist==1)return (int)cx-(int)(p&63);
    if(wrist==2)return (int)(p>>6)-(int)cy;
    return (int)(p&63)-(int)cx;
}
static uint16_t queue[1024];
static unsigned component(uint8_t *map,unsigned seed,unsigned id,unsigned cx,unsigned cy,unsigned *tip,unsigned *far){
    unsigned head=0,tail=1,n=0;queue[0]=(uint16_t)seed;map[seed]=(uint8_t)id;
    while(head!=tail){
        unsigned p=queue[head],x=p&63,k,neighbors[4];head=(head+1)&1023;n++;
        if(tip){unsigned d=d2(p,cx,cy);if(d>*far){*far=d;*tip=p;}}
        neighbors[0]=x?p-1:4096;neighbors[1]=x<63?p+1:4096;
        neighbors[2]=p>=64?p-64:4096;neighbors[3]=p<4032?p+64:4096;
        for(k=0;k<4;k++)if(neighbors[k]<4096&&map[neighbors[k]]==255){
            unsigned next=(tail+1)&1023;if(next==head)return 0;
            map[neighbors[k]]=(uint8_t)id;queue[tail]=(uint16_t)neighbors[k];tail=next;
        }
    }
    return n;
}
static unsigned edge_pixel(unsigned edge,unsigned offset,unsigned inset){
    if(edge==0)return (63-inset)*64+offset;
    if(edge==1)return offset*64+63-inset;
    if(edge==2)return inset*64+offset;
    return offset*64+inset;
}
static unsigned edge_run(const uint8_t *map,unsigned edge,unsigned id){
    unsigned run=0,longest=0;
    for(unsigned offset=2;offset<62;offset++){
        if(map[edge_pixel(edge,offset,0)]==id||map[edge_pixel(edge,offset,1)]==id){
            if(++run>longest)longest=run;
        }else run=0;
    }
    return longest;
}
void finger_count(uint8_t *rgb,FingerCount *out){
    uint8_t *distance=rgb,*labels=rgb+4096,*scratch=rgb+8192;
    unsigned i,x,y,id=0,best=0,area=0,maxd=0,center=0,wrist=0;
    memset(out,0,sizeof(*out));out->count=-1;
    for(i=0;i<4096;i++){
        int r=rgb[3*i],g=rgb[3*i+1],b=rgb[3*i+2];
        int cb=128+(-43*r-85*g+128*b)/256,cr=128+(128*r-107*g-21*b)/256;
        int hi=r>g?r:g,lo=r<g?r:g;if(b>hi)hi=b;if(b<lo)lo=b;
        hand[i]=(r>40&&r>g&&hi-lo>10&&cr>=133&&cr<=180&&cb>=76&&cb<=132)?1:0;
    }
    /* Fill tiny gaps and suppress isolated colour noise without joining fingers. */
    memcpy(scratch,hand,4096);
    for(y=1;y<63;y++)for(x=1;x<63;x++){
        unsigned p=y*64+x,n=0;int dy,dx;
        for(dy=-1;dy<=1;dy++)for(dx=-1;dx<=1;dx++)n+=hand[(int)p+dy*64+dx];
        if(!hand[p]&&n>=6)scratch[p]=1;
        if(hand[p]&&n<=2)scratch[p]=0;
    }
    for(i=0;i<4096;i++)labels[i]=scratch[i]?255:0;
    for(i=0;i<4096&&id<254;i++)if(labels[i]==255){
        unsigned n=component(labels,i,++id,0,0,0,0),contacts=0;
        int has_wrist=0;
        if(!n)return;
        if(n<120||n>2600||n<=area)continue;
        for(unsigned edge=0;edge<4;edge++){
            unsigned run=edge_run(labels,edge,id);
            if(run>=7)contacts++;
            if(run>=3&&run<=35)has_wrist=1;
        }
        /* A detached face can be larger than the hand but has no wrist at the guide edge. */
        if(has_wrist&&!(contacts>=2&&n>1400)){area=n;best=id;}
    }
    if(area<120||area>2600)return;
    for(i=0;i<4096;i++){hand[i]=(uint8_t)(labels[i]==best);distance[i]=hand[i]?200:0;}
    for(y=0;y<64;y++)for(x=0;x<64;x++){
        unsigned p=y*64+x,d=distance[p],v;if(!d)continue;
        if(x==0||y==0||x==63||y==63){distance[p]=3;continue;}
        v=distance[p-1]+3;if(v<d)d=v;v=distance[p-64]+3;if(v<d)d=v;
        v=distance[p-65]+4;if(v<d)d=v;v=distance[p-63]+4;if(v<d)d=v;distance[p]=(uint8_t)d;
    }
    for(i=4096;i-->0;){
        unsigned d=distance[i],v;x=i&63;y=i>>6;if(!d||x==0||y==0||x==63||y==63)continue;
        v=distance[i+1]+3;if(v<d)d=v;v=distance[i+64]+3;if(v<d)d=v;
        v=distance[i+63]+4;if(v<d)d=v;v=distance[i+65]+4;if(v<d)d=v;distance[i]=(uint8_t)d;
        if(y>=6&&y<=57&&x>=6&&x<=57&&d>maxd){maxd=d;center=i;}
    }
    if(maxd<12||maxd>45)return;
    out->area=area;out->cx=center&63;out->cy=center>>6;out->radius=maxd;
    {
        unsigned edge,contacts=0;float score=0;
        for(edge=0;edge<4;edge++){
            unsigned n=0,longest=edge_run(hand,edge,1),dist;
            for(i=2;i<62;i++){
                if(hand[edge_pixel(edge,i,0)]||hand[edge_pixel(edge,i,1)])n++;
            }
            if(longest<3||n>35)continue;
            if(longest>=7)contacts++;
            dist=edge==0?63-out->cy:edge==1?63-out->cx:edge==2?out->cy:out->cx;
            if((float)longest/(dist+1)>score){score=(float)longest/(dist+1);wrist=edge;}
        }
        /* A large region crossing multiple borders is ambiguous (often face+hand). */
        if(score==0||(contacts>=2&&area>1400)){out->area=0;return;}
    }
    {
        unsigned scale,best_count=0,best_reach=0,short_count=0;
        unsigned support[6]={0},reach_by_count[6]={0};
        uint8_t best_tips[5][2]={{0}},tips_by_count[6][5][2]={0},shorts[16][2];
        for(scale=125;scale<=205;scale+=10){
            unsigned cut=maxd*scale/100,n=0,reach=0;uint8_t tips[6][2]={{0}};id=0;
            for(i=0;i<4096;i++)labels[i]=(hand[i]&&forward(i,out->cx,out->cy,wrist)>-(int)(maxd/6)&&d2(i,out->cx,out->cy)*9>cut*cut)?255:0;
            for(i=0;i<4096&&id<254;i++)if(labels[i]==255){
                unsigned tip=i,far=0,size=component(labels,i,++id,out->cx,out->cy,&tip,&far);
                if(!size)return;
                if(size<3)continue;
                if((tip&63)<2||(tip&63)>61||(tip>>6)<2||(tip>>6)>61)continue;
                if(far*900<maxd*maxd*324||forward(tip,out->cx,out->cy,wrist)<=0){
                    if(far*900>=maxd*maxd*225&&short_count<16){
                        unsigned j;int duplicate=0;
                        for(j=0;j<short_count;j++)if(d2(tip,shorts[j][0],shorts[j][1])<9)duplicate=1;
                        if(!duplicate){shorts[short_count][0]=(uint8_t)(tip&63);shorts[short_count++][1]=(uint8_t)(tip>>6);}
                    }
                    continue;
                }
                if(n<6){tips[n][0]=(uint8_t)(tip&63);tips[n][1]=(uint8_t)(tip>>6);}n++;reach+=far;
            }
            if(n>0&&n<=5){
                support[n]++;
                if(reach>reach_by_count[n]){
                    reach_by_count[n]=reach;
                    memcpy(tips_by_count[n],tips,sizeof(best_tips));
                }
            }
        }
        /* A one-off contour split is too weak to add a finger. */
        for(unsigned count=5;count>0;count--)if(support[count]>=2){
            best_count=count;best_reach=reach_by_count[count];
            memcpy(best_tips,tips_by_count[count],sizeof(best_tips));
            break;
        }
        /* A shorter lateral component can be the thumb, only beside four long fingers. */
        if(best_count==4){
            unsigned j,k,pick=16,reach=0;int ax=0,ay=0;
            for(j=0;j<4;j++){ax+=(int)best_tips[j][0]-(int)out->cx;ay+=(int)best_tips[j][1]-(int)out->cy;}
            for(j=0;j<short_count;j++){
                int dx=(int)shorts[j][0]-(int)out->cx,dy=(int)shorts[j][1]-(int)out->cy;
                float cross=(float)(dx*ay-dy*ax),dot=(float)(dx*ax+dy*ay);unsigned far=(unsigned)(dx*dx+dy*dy),near=4096;
                for(k=0;k<4;k++){unsigned d=d2(shorts[j][1]*64+shorts[j][0],best_tips[k][0],best_tips[k][1]);if(d<near)near=d;}
                if(cross*cross<dot*dot*.6f||near*900<maxd*maxd*64)continue;
                if(far>reach){reach=far;pick=j;}
            }
            if(pick<16){best_tips[4][0]=shorts[pick][0];best_tips[4][1]=shorts[pick][1];best_count=5;}
        }
        /* A lone short bulge can be a face edge or bent knuckle, not an index finger. */
        if(best_count==1&&best_reach*900<maxd*maxd*529)return;
        if(best_count){out->count=(int)best_count;memcpy(out->tips,best_tips,sizeof(best_tips));}
    }
}
