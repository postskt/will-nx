#pragma once
// First word counts region descriptors. Color groups contain multiples of 16 pixels.
// Each group stores either RGB24 or exact RGBA entries and 8/12/16-bit indices.
static bool applyPalette(Word *frame,size_t pixels,const Word *src,size_t words,Word *tmp,bool fine=false){
 if(!words)return true;
 size_t count=*src++,remain=words-1,used=0;
 if(!count||count>pixels/(fine?4:16)||count>remain)return false;
 auto regions=src;src+=count;remain-=count;
 while(remain){
  Word header=*src++;--remain;
  size_t n=(header>>16)*16,colors=header&65535;
  if(!n||n>pixels-used||colors>n)return false;
  size_t need=!colors?n*3/4:fine&&colors<=16?n/8:colors<=256?n/4:colors<=4096?n*3/8:n/2;
  if(remain<colors+need)return false;
  const Word*pal=src;src+=colors;
  Word*d=tmp+used;
  if(!colors){
   for(size_t j=0;j<n;j+=4,d+=4,src+=3){
    Word x=src[0],y=src[1],z=src[2];
    d[0]=x|0xff000000u;d[1]=(x>>24)|(y<<8)|0xff000000u;
    d[2]=(y>>16)|(z<<16)|0xff000000u;d[3]=(z>>8)|0xff000000u;
   }
  }else if(fine&&colors<=16){
   for(size_t j=0;j<n;j+=8,d+=8){
    Word a=*src++;
    for(int k=0;k<8;k++,a>>=4){if((a&15)>=colors)return false;d[k]=pal[a&15];}
   }
  }else if(colors<=256){
   for(size_t j=0;j<n;j+=4,d+=4){
    Word a=*src++,i=a&255,k=(a>>8)&255,l=(a>>16)&255,m=a>>24;
    if((i>=colors)|(k>=colors)|(l>=colors)|(m>=colors))return false;
    d[0]=pal[i];d[1]=pal[k];d[2]=pal[l];d[3]=pal[m];
   }
  }else if(colors<=4096){
   for(size_t j=0;j<n;j+=8,d+=8,src+=3){
    Word a=src[0],b=src[1],c=src[2];
    Word i=a&4095,k=(a>>12)&4095,l=((a>>24)|(b<<8))&4095,m=(b>>4)&4095;
    Word u=(b>>16)&4095,v=((b>>28)|(c<<4))&4095,w=(c>>8)&4095,x=c>>20;
    if((i>=colors)|(k>=colors)|(l>=colors)|(m>=colors)|(u>=colors)|(v>=colors)|(w>=colors)|(x>=colors))return false;
    d[0]=pal[i];d[1]=pal[k];d[2]=pal[l];d[3]=pal[m];d[4]=pal[u];d[5]=pal[v];d[6]=pal[w];d[7]=pal[x];
   }
  }else{
   for(size_t j=0;j<n;j+=2,d+=2){
    Word a=*src++,i=a&65535,k=a>>16;
    if((i>=colors)|(k>=colors))return false;
    d[0]=pal[i];d[1]=pal[k];
   }
  }
  used+=n;remain-=colors+need;
 }
 size_t pos=0;
 for(size_t j=0;j<count;j++){
  Word a=regions[j],at=fine?(a&131071)*4:(a&65535)*16,len=fine?(a>>17)*4:(a>>16)*16;
  if(!len||at+len>pixels||pos+len>used)return false;
  if(len<128){for(unsigned i=0;i<len;i++)frame[at+i]=tmp[pos+i];}
  else memcpy(frame+at,tmp+pos,len*4);
  pos+=len;
 }
 return fine?pos<=used&&used-pos<16:pos==used;
}
