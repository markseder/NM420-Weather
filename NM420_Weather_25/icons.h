#pragma once
// 34 x 26 px. WMO weather codes.
void weatherIcon(int x,int y,int c){
 auto &d=*_activeDisplay;
 constexpr auto K=GxEPD_BLACK,R=GxEPD_RED,W=GxEPD_WHITE;
 auto line=[&](int a,int b,int e,int f,int col){d.drawLine(x+a,y+b,x+e,y+f,col);};
 auto dot=[&](int a,int b,int r,int col){d.fillCircle(x+a,y+b,r,col);};
 if(c<=2){
   int sx=c?10:17,sy=c?9:12;
   for(int i=0;i<8;i++){
     float a=i*PI/4;
     int r=c?7:9;
     line(sx+round((r-2)*cos(a)),sy+round((r-2)*sin(a)),sx+round((r+1)*cos(a)),sy+round((r+1)*sin(a)),R);
   }
   dot(sx,sy,c?4:6,R);
   if(!c){dot(15,11,1,K);dot(19,11,1,K);line(15,14,17,15,K);line(17,15,19,14,K);return;}
 }
 if(c==45||c==48){
   for(int i=0;i<4;i++)line(2+i%2*5,5+i*5,26+i%2*5,5+i*5,K);
   return;
 }
 for(int i=0;i<2;i++){
   int col=i?W:K;
   dot(9,12,5-i,col);dot(17,9,8-i,col);dot(25,12,5-i,col);
   d.fillRect(x+9,y+10,17,8-i,col);
 }
 if(c<=3)return;
 if(c>=95){
   d.fillTriangle(x+16,y+13,x+21,y+13,x+12,y+21,R);
   d.fillTriangle(x+16,y+18,x+21,y+18,x+13,y+25,R);return;
 }
 for(int a:{8,17,26}){
   if((c>=71&&c<=77)||c>=85){
     line(a-2,20,a+2,24,K);line(a-2,24,a+2,20,K);line(a-3,22,a+3,22,K);
   }else if(c<60)dot(a,22,1,K);
   else {line(a+1,20,a-2,24,K);line(a+2,20,a-1,24,K);}
 }
}
