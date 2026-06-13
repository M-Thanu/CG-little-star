/*  scene3.cpp  —  "The Forest"
    Duration : ~60s at 60fps (3600 frames)

    Story: Star falls from sky into a sunny forest → slides along the
    forest floor meeting a butterfly and a monkey jumping tree-to-tree
    → encounters a thicket → Scared → Determined → bursts through →
    bush collapses revealing a blue triangle → star collects it →
    both rise together → flash → scene 4

    Phases  (frames @ 60fps)
    ────────────────────────
    PH_FALL       0–300    star falls from sky, hits ground, bounces   (5s)
    PH_ROLL       300–1200 star slides right, sees butterfly + monkey  (15s)
    PH_THICKET    1200–2100 thicket revealed, star slows               (15s)
    PH_CHARGE     2100–2700 anticipation + charge run-up               (10s)
    PH_BURST      2700–3300 burst through, bush collapses, triangle
                            revealed, star collects it                  (10s)
    PH_RISE       3300–3600 star + triangle rocket up together,
                            flash → scene 4                            (5s)
*/

#include <GL/glut.h>
#include "star.h"
#include <cmath>
#include <vector>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
static const float PI = (float)M_PI;

// ════════════════════════════════════════════════════════════════
//  PHASES
// ════════════════════════════════════════════════════════════════
enum Phase {
    PH_FALL=0, PH_ROLL, PH_THICKET, PH_CHARGE, PH_BURST, PH_RISE
};
static Phase phase   = PH_FALL;
static int   phTimer = 0;
static int   gTimer  = 0;

// ════════════════════════════════════════════════════════════════
//  LIANG-BARSKY  (sun-ray & bird trail clipping)
// ════════════════════════════════════════════════════════════════
static bool liangBarsky(float x0,float y0,float x1,float y1,
                         float&cx0,float&cy0,float&cx1,float&cy1)
{
    float dx=x1-x0,dy=y1-y0;
    float p[4]={-dx,dx,-dy,dy}, q[4]={x0,800-x0,y0,600-y0};
    float t0=0,t1=1;
    for(int i=0;i<4;i++){
        if(fabsf(p[i])<1e-6f){ if(q[i]<0) return false; }
        else{ float t=q[i]/p[i]; if(p[i]<0){if(t>t0)t0=t;}else{if(t<t1)t1=t;} }
        if(t0>t1) return false;
    }
    cx0=x0+t0*dx; cy0=y0+t0*dy; cx1=x0+t1*dx; cy1=y0+t1*dy;
    return true;
}

// ════════════════════════════════════════════════════════════════
//  SUTHERLAND-HODGMAN  (thorn polygons, butterfly wings)
// ════════════════════════════════════════════════════════════════
struct Pt2 { float x,y; };
static std::vector<Pt2> clipEdge(const std::vector<Pt2>& poly,
    float ax,float ay,float bx,float by)
{
    std::vector<Pt2> out;
    if(poly.empty()) return out;
    int n=(int)poly.size();
    float nx=-(by-ay),ny=bx-ax;
    auto inside=[&](Pt2 p){ return nx*(p.x-ax)+ny*(p.y-ay)>=0; };
    auto intersect=[&](Pt2 a,Pt2 b)->Pt2{
        float dax=b.x-a.x,day=b.y-a.y,dcx=bx-ax,dcy=by-ay;
        float t=((ax-a.x)*dcy-(ay-a.y)*dcx)/(dax*dcy-day*dcx);
        return {a.x+t*dax,a.y+t*day};
    };
    for(int i=0;i<n;i++){
        Pt2 cur=poly[i],prev=poly[(i+n-1)%n];
        bool ci=inside(cur),pi=inside(prev);
        if(ci){ if(!pi) out.push_back(intersect(prev,cur)); out.push_back(cur); }
        else if(pi) out.push_back(intersect(prev,cur));
    }
    return out;
}
static std::vector<Pt2> shClip(std::vector<Pt2> p){
    p=clipEdge(p,0,0,0,600);    p=clipEdge(p,0,600,800,600);
    p=clipEdge(p,800,600,800,0); p=clipEdge(p,800,0,0,0);
    return p;
}
static void drawPoly(const std::vector<Pt2>& p){
    if(p.size()<3) return;
    glBegin(GL_POLYGON); for(auto& v:p) glVertex2f(v.x,v.y); glEnd();
}

// ════════════════════════════════════════════════════════════════
//  DAYTIME SKY  (scan-line fill gradient quads)
// ════════════════════════════════════════════════════════════════
static void drawSkyBg(){
    float skyC[5][3]={
        {0.25f,0.52f,0.90f},
        {0.38f,0.65f,0.96f},
        {0.52f,0.76f,0.98f},
        {0.66f,0.86f,0.99f},
        {0.80f,0.93f,1.00f},
    };
    for(int i=0;i<5;i++){
        int y0=(int)(240+i*72), y1=y0+72;
        glColor3f(skyC[i][0],skyC[i][1],skyC[i][2]);
        glBegin(GL_QUADS);
        glVertex2i(0,y0); glVertex2i(800,y0);
        glVertex2i(800,y1); glVertex2i(0,y1);
        glEnd();
    }
}

// ════════════════════════════════════════════════════════════════
//  SUN  (rotating rays — rotation matrix + Liang-Barsky clip)
// ════════════════════════════════════════════════════════════════
static float sunAngle=0.0f;

static void drawSun(float cx,float cy){
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(1.0f,0.95f,0.40f,0.12f);
    drawCircle((int)cx,(int)cy,62);
    drawCircle((int)cx,(int)cy,55);
    glDisable(GL_BLEND);

    glColor3f(1.0f,0.90f,0.20f);
    for(int i=0;i<12;i++){
        float a = sunAngle + i*(2.0f*PI/12.0f);
        float x0=cx+cosf(a)*30.0f, y0=cy+sinf(a)*30.0f;
        float x1=cx+cosf(a)*58.0f, y1=cy+sinf(a)*58.0f;
        float rcx0,rcy0,rcx1,rcy1;
        if(liangBarsky(x0,y0,x1,y1,rcx0,rcy0,rcx1,rcy1))
            drawLine((int)rcx0,(int)rcy0,(int)rcx1,(int)rcy1);
    }
    glColor3f(1.0f,0.96f,0.50f);
    for(int i=0;i<12;i++){
        float a = sunAngle + (i+0.5f)*(2.0f*PI/12.0f);
        float x0=cx+cosf(a)*30.0f, y0=cy+sinf(a)*30.0f;
        float x1=cx+cosf(a)*44.0f, y1=cy+sinf(a)*44.0f;
        float rcx0,rcy0,rcx1,rcy1;
        if(liangBarsky(x0,y0,x1,y1,rcx0,rcy0,rcx1,rcy1))
            drawLine((int)rcx0,(int)rcy0,(int)rcx1,(int)rcy1);
    }
    float pulse=0.96f+0.04f*sinf(gTimer*0.04f);
    glColor3f(1.0f,0.92f,0.10f);
    fillCircle(cx,cy,30.0f*pulse);
    glColor3f(1.0f,0.98f,0.70f);
    fillCircle(cx,cy,16.0f*pulse);
    glColor3f(0.95f,0.72f,0.0f);
    drawCircle((int)cx,(int)cy,(int)(30.0f*pulse));
}

// ════════════════════════════════════════════════════════════════
//  CLOUDS  (scan-line fill puffs, translate left)
// ════════════════════════════════════════════════════════════════
struct Cloud { float x,y,speed,scale; };
static Cloud clouds[4];

static void drawCloud(float cx,float cy,float sc){
    glColor3f(0.98f,0.98f,0.98f);
    fillCircle(cx,      cy,    22*sc);
    fillCircle(cx+18*sc,cy-5*sc,18*sc);
    fillCircle(cx-18*sc,cy-4*sc,16*sc);
    fillCircle(cx+32*sc,cy+4*sc,14*sc);
    fillCircle(cx-30*sc,cy+4*sc,13*sc);
    glColor3f(0.88f,0.88f,0.90f);
    drawCircle((int)cx,       (int)cy,      (int)(22*sc));
    drawCircle((int)(cx+18*sc),(int)(cy-5*sc),(int)(18*sc));
    drawCircle((int)(cx-18*sc),(int)(cy-4*sc),(int)(16*sc));
}

static void drawClouds(){
    for(auto& c:clouds) drawCloud(c.x,c.y,c.scale);
}

// ════════════════════════════════════════════════════════════════
//  BIRDS  (Bresenham wings, Liang-Barsky trail, translate)
// ════════════════════════════════════════════════════════════════
struct Bird { float x,y,speed,ph; };
static Bird birds[5];

static void drawBird(float bx,float by,float flapT){
    float flap=sinf(flapT)*12.0f;
    drawLine((int)bx,(int)by,(int)(bx-14),(int)(by+flap));
    drawLine((int)(bx-14),(int)(by+flap),(int)(bx-22),(int)(by+flap-4));
    drawLine((int)bx,(int)by,(int)(bx+14),(int)(by+flap));
    drawLine((int)(bx+14),(int)(by+flap),(int)(bx+22),(int)(by+flap-4));
    drawLine((int)(bx-4),(int)by,(int)(bx+4),(int)by);
}

static void drawBirds(float t){
    glColor3f(0.12f,0.08f,0.05f);
    for(auto& b:birds){
        drawBird(b.x,b.y,t*5.5f+b.ph);
        float cx0,cy0,cx1,cy1;
        glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
        if(liangBarsky(b.x+25,b.y,b.x+55,b.y,cx0,cy0,cx1,cy1)){
            glColor4f(0.12f,0.08f,0.05f,0.15f);
            drawLine((int)cx0,(int)cy0,(int)cx1,(int)cy1);
        }
        glDisable(GL_BLEND);
    }
}

// ════════════════════════════════════════════════════════════════
//  GROUND
// ════════════════════════════════════════════════════════════════
static void drawGround(){
    glColor3f(0.38f,0.24f,0.10f);
    glBegin(GL_QUADS);
    glVertex2i(0,0); glVertex2i(800,0);
    glVertex2i(800,120); glVertex2i(0,120);
    glEnd();
    glColor3f(0.22f,0.55f,0.12f);
    glBegin(GL_QUADS);
    glVertex2i(0,108); glVertex2i(800,108);
    glVertex2i(800,126); glVertex2i(0,126);
    glEnd();
    glColor3f(0.30f,0.18f,0.07f);
    glBegin(GL_QUADS);
    glVertex2i(0,0); glVertex2i(800,0);
    glVertex2i(800,40); glVertex2i(0,40);
    glEnd();
    glColor3f(0.48f,0.32f,0.16f);
    for(int x=20;x<800;x+=38) drawCircle(x,72,4);
    for(int x=38;x<800;x+=55) drawCircle(x,50,3);
    glColor3f(0.18f,0.48f,0.08f);
    drawLine(0,122,800,122);
}

// ════════════════════════════════════════════════════════════════
//  GRASS BLADES  (shear matrix sway)
// ════════════════════════════════════════════════════════════════
static void drawGrassBlade(float bx,float by,float h,float shear){
    float tx=bx+shear*h, w=2.8f;
    glColor3f(0.22f,0.58f,0.12f);
    glBegin(GL_QUADS);
    glVertex2f(bx-w,by); glVertex2f(bx+w,by);
    glVertex2f(tx+w*0.3f,by+h); glVertex2f(tx-w*0.3f,by+h);
    glEnd();
    glColor3f(0.14f,0.42f,0.07f);
    drawLine((int)(bx-w),(int)by,(int)(tx-w*0.3f),(int)(by+h));
}

static void drawGrassRow(float shear){
    for(int i=0;i<24;i++){
        float bx=(float)(i*36+8);
        float h=18.0f+7.0f*sinf(i*1.7f);
        drawGrassBlade(bx,124,h,shear);
    }
}

// ════════════════════════════════════════════════════════════════
//  TREE  (fixed positions, Bresenham trunk + branches, filled canopy)
// ════════════════════════════════════════════════════════════════
static void drawTree(float cx,float groundY,float sway){
    float trunkH=155.0f+25.0f*sinf(cx*0.031f);
    float trunkW=10.0f;
    float topY  =groundY+trunkH;

    glColor3f(0.35f,0.20f,0.07f);
    glBegin(GL_QUADS);
    glVertex2f(cx-trunkW,groundY);   glVertex2f(cx+trunkW,groundY);
    glVertex2f(cx+trunkW*0.6f,topY); glVertex2f(cx-trunkW*0.6f,topY);
    glEnd();
    glColor3f(0.22f,0.12f,0.04f);
    drawLine((int)(cx-trunkW),(int)groundY,(int)(cx-trunkW*0.6f),(int)topY);
    drawLine((int)(cx+trunkW),(int)groundY,(int)(cx+trunkW*0.6f),(int)topY);
    glColor3f(0.28f,0.16f,0.05f);
    for(int i=1;i<=4;i++){
        float ty=groundY+trunkH*(float)i/5.0f;
        float xo=sinf(cx*0.05f+i)*3.0f;
        drawLine((int)(cx-trunkW*0.5f+xo),(int)ty,
                 (int)(cx+trunkW*0.4f+xo),(int)(ty+16));
    }

    float bLen=55.0f+18.0f*sinf(cx*0.02f);
    glColor3f(0.28f,0.16f,0.05f);
    float lbx=cx-bLen*cosf(PI/4.0f+sway*0.5f);
    float lby=topY+bLen*sinf(PI/4.0f+sway*0.5f);
    float rbx=cx+bLen*cosf(PI/4.0f-sway*0.5f);
    float rby=topY+bLen*sinf(PI/4.0f-sway*0.5f);
    drawLine((int)cx,(int)topY,(int)lbx,(int)lby);
    drawLine((int)cx,(int)topY,(int)rbx,(int)rby);
    float sb=bLen*0.50f;
    drawLine((int)lbx,(int)lby,(int)(lbx-sb*0.6f),(int)(lby+sb*0.55f));
    drawLine((int)lbx,(int)lby,(int)(lbx+sb*0.4f),(int)(lby+sb*0.65f));
    drawLine((int)rbx,(int)rby,(int)(rbx+sb*0.6f),(int)(rby+sb*0.55f));
    drawLine((int)rbx,(int)rby,(int)(rbx-sb*0.4f),(int)(rby+sb*0.65f));

    glColor3f(0.12f,0.42f,0.06f);
    glBegin(GL_TRIANGLES);
    glVertex2f(cx+sway*22,topY+90); glVertex2f(cx-72,topY-8); glVertex2f(cx+72,topY-8);
    glEnd();
    glColor3f(0.16f,0.50f,0.08f);
    glBegin(GL_TRIANGLES);
    glVertex2f(cx+sway*15,topY+65); glVertex2f(cx-55,topY+12); glVertex2f(cx+55,topY+12);
    glEnd();
    glColor3f(0.20f,0.58f,0.10f);
    glBegin(GL_TRIANGLES);
    glVertex2f(cx+sway*8,topY+42); glVertex2f(cx-40,topY+22); glVertex2f(cx+40,topY+22);
    glEnd();
    glColor3f(0.08f,0.28f,0.03f);
    drawLine((int)(cx+sway*22),(int)(topY+90),(int)(cx-72),(int)(topY-8));
    drawLine((int)(cx+sway*22),(int)(topY+90),(int)(cx+72),(int)(topY-8));
}

static const float TREE_X[7]={60,175,305,435,545,665,770};

static float treeHangY(int idx){
    float cx=TREE_X[idx];
    float trunkH=155.0f+25.0f*sinf(cx*0.031f);
    float topY=124.0f+trunkH;
    float bLen=55.0f+18.0f*sinf(cx*0.02f);
    return topY + bLen*sinf(PI/4.0f);
}

static float treeHangX(int idx){
    float cx=TREE_X[idx];
    float bLen=55.0f+18.0f*sinf(cx*0.02f);
    return cx + bLen*cosf(PI/4.0f);
}

static void drawForest(float sway){
    for(int i=0;i<7;i++) drawTree(TREE_X[i],124.0f,sway);
}

// ════════════════════════════════════════════════════════════════
//  BUTTERFLY
// ════════════════════════════════════════════════════════════════
static float butterflyX=700.0f, butterflyY=280.0f;
static float butterflyAngle=0.0f;

static void drawButterfly(float cx,float cy,float t,float flapPh){
    float flapAngle = 35.0f + 30.0f*sinf(t*6.0f+flapPh);

    glPushMatrix();
    glTranslatef(cx,cy,0);

    // Upper-left wing
    glPushMatrix();
    glRotatef(180.0f-flapAngle,0,0,1);
    std::vector<Pt2> ulw={
        {0,0},{-5,-4},{-22,-6},{-38,-10},{-46,-26},{-42,-40},
        {-30,-48},{-14,-42},{-4,-28},{-1,-12}
    };
    auto clUL=shClip(ulw);
    glColor3f(0.08f,0.04f,0.01f); drawPoly(clUL);
    std::vector<Pt2> ulInner={
        {-2,-5},{-18,-8},{-34,-13},{-40,-27},{-36,-39},
        {-25,-45},{-11,-38},{-4,-25},{-2,-13}
    };
    glColor3f(0.92f,0.35f,0.04f); drawPoly(shClip(ulInner));
    std::vector<Pt2> ulHighlight={
        {-2,-6},{-10,-9},{-16,-18},{-12,-28},{-4,-26},{-2,-14}
    };
    glColor3f(1.0f,0.55f,0.10f); drawPoly(shClip(ulHighlight));
    glColor3f(0.96f,0.96f,0.94f);
    fillEllipse(-30,-10,4,3); fillEllipse(-39,-19,3,3);
    fillEllipse(-41,-31,3,4); fillEllipse(-33,-41,4,3);
    fillEllipse(-19,-45,4,2);
    glColor3f(0.08f,0.04f,0.01f);
    drawLine(0,0,-37,-26); drawLine(-8,-7,-36,-17); drawLine(-5,-13,-28,-37);
    glColor3f(0.04f,0.02f,0.01f);
    for(int i=0;i<(int)clUL.size();i++){
        int j=(i+1)%(int)clUL.size();
        drawLine((int)clUL[i].x,(int)clUL[i].y,(int)clUL[j].x,(int)clUL[j].y);
    }
    glPopMatrix();

    // Upper-right wing (reflection)
    glPushMatrix();
    glScalef(-1,1,1);
    glRotatef(180.0f-flapAngle,0,0,1);
    std::vector<Pt2> urw={
        {0,0},{-5,-4},{-22,-6},{-38,-10},{-46,-26},{-42,-40},
        {-30,-48},{-14,-42},{-4,-28},{-1,-12}
    };
    auto clUR=shClip(urw);
    glColor3f(0.08f,0.04f,0.01f); drawPoly(clUR);
    std::vector<Pt2> urInner={
        {-2,-5},{-18,-8},{-34,-13},{-40,-27},{-36,-39},
        {-25,-45},{-11,-38},{-4,-25},{-2,-13}
    };
    glColor3f(0.92f,0.35f,0.04f); drawPoly(shClip(urInner));
    std::vector<Pt2> urHighlight={
        {-2,-6},{-10,-9},{-16,-18},{-12,-28},{-4,-26},{-2,-14}
    };
    glColor3f(1.0f,0.55f,0.10f); drawPoly(shClip(urHighlight));
    glColor3f(0.96f,0.96f,0.94f);
    fillEllipse(-30,-10,4,3); fillEllipse(-39,-19,3,3);
    fillEllipse(-41,-31,3,4); fillEllipse(-33,-41,4,3);
    fillEllipse(-19,-45,4,2);
    glColor3f(0.08f,0.04f,0.01f);
    drawLine(0,0,-37,-26); drawLine(-8,-7,-36,-17); drawLine(-5,-13,-28,-37);
    glColor3f(0.04f,0.02f,0.01f);
    for(int i=0;i<(int)clUR.size();i++){
        int j=(i+1)%(int)clUR.size();
        drawLine((int)clUR[i].x,(int)clUR[i].y,(int)clUR[j].x,(int)clUR[j].y);
    }
    glPopMatrix();

    // Lower-left wing
    glPushMatrix();
    glRotatef(160.0f-flapAngle*0.7f,0,0,1);
    std::vector<Pt2> llw={
        {0,0},{-4,3},{-16,6},{-30,10},{-38,22},{-36,34},
        {-24,38},{-12,30},{-4,18},{-1,8}
    };
    auto clLL=shClip(llw);
    glColor3f(0.08f,0.04f,0.01f); drawPoly(clLL);
    std::vector<Pt2> llInner={
        {-2,3},{-13,7},{-27,12},{-33,22},{-30,32},
        {-20,35},{-10,27},{-4,16},{-2,8}
    };
    glColor3f(0.96f,0.70f,0.04f); drawPoly(shClip(llInner));
    std::vector<Pt2> tealPatch={
        {-4,5},{-16,8},{-20,17},{-13,21},{-5,14}
    };
    glColor3f(0.10f,0.52f,0.62f); drawPoly(shClip(tealPatch));
    glColor3f(0.96f,0.96f,0.94f);
    fillEllipse(-26,14,3,2); fillEllipse(-28,24,3,2); fillEllipse(-20,32,4,2);
    glColor3f(0.08f,0.04f,0.01f);
    drawLine(0,0,-28,22); drawLine(-7,6,-30,16);
    glColor3f(0.04f,0.02f,0.01f);
    for(int i=0;i<(int)clLL.size();i++){
        int j=(i+1)%(int)clLL.size();
        drawLine((int)clLL[i].x,(int)clLL[i].y,(int)clLL[j].x,(int)clLL[j].y);
    }
    glPopMatrix();

    // Lower-right wing (reflection)
    glPushMatrix();
    glScalef(-1,1,1);
    glRotatef(160.0f-flapAngle*0.7f,0,0,1);
    std::vector<Pt2> lrw={
        {0,0},{-4,3},{-16,6},{-30,10},{-38,22},{-36,34},
        {-24,38},{-12,30},{-4,18},{-1,8}
    };
    auto clLR=shClip(lrw);
    glColor3f(0.08f,0.04f,0.01f); drawPoly(clLR);
    std::vector<Pt2> lrInner={
        {-2,3},{-13,7},{-27,12},{-33,22},{-30,32},
        {-20,35},{-10,27},{-4,16},{-2,8}
    };
    glColor3f(0.96f,0.70f,0.04f); drawPoly(shClip(lrInner));
    std::vector<Pt2> tealPatch2={
        {-4,5},{-16,8},{-20,17},{-13,21},{-5,14}
    };
    glColor3f(0.10f,0.52f,0.62f); drawPoly(shClip(tealPatch2));
    glColor3f(0.96f,0.96f,0.94f);
    fillEllipse(-26,14,3,2); fillEllipse(-28,24,3,2); fillEllipse(-20,32,4,2);
    glColor3f(0.08f,0.04f,0.01f);
    drawLine(0,0,-28,22); drawLine(-7,6,-30,16);
    glColor3f(0.04f,0.02f,0.01f);
    for(int i=0;i<(int)clLR.size();i++){
        int j=(i+1)%(int)clLR.size();
        drawLine((int)clLR[i].x,(int)clLR[i].y,(int)clLR[j].x,(int)clLR[j].y);
    }
    glPopMatrix();

    // Body
    glColor3f(0.10f,0.08f,0.05f);
    fillEllipse(0,2,5,7);
    glColor3f(0.04f,0.02f,0.01f);
    drawCircle(0,2,5);
    for(int i=0;i<5;i++){
        float segY=-8.0f-i*6.0f;
        glColor3f(i%2==0?0.10f:0.88f, i%2==0?0.08f:0.72f, i%2==0?0.05f:0.05f);
        fillEllipse(0,segY,4,4);
        glColor3f(0.04f,0.02f,0.01f);
        drawCircle(0,(int)segY,4);
    }
    glColor3f(0.10f,0.08f,0.05f);
    fillCircle(0,14,5);
    glColor3f(0.35f,0.80f,0.15f);
    fillCircle(-3,15,2); fillCircle(3,15,2);
    glColor3f(0.04f,0.02f,0.01f);
    drawCircle(-3,15,2); drawCircle(3,15,2);
    drawCircle(0,14,5);

    // Antennae
    glColor3f(0.10f,0.06f,0.02f);
    drawLine(0,14,-5,20); drawLine(-5,20,-9,27); drawLine(-9,27,-12,34);
    glColor3f(0.08f,0.04f,0.01f);
    fillCircle(-13,37,3);
    glColor3f(0.10f,0.06f,0.02f);
    drawCircle(-13,37,3);
    drawLine(0,14,5,20); drawLine(5,20,9,27); drawLine(9,27,12,34);
    glColor3f(0.08f,0.04f,0.01f);
    fillCircle(13,37,3);
    glColor3f(0.10f,0.06f,0.02f);
    drawCircle(13,37,3);

    glPopMatrix();
}

// ════════════════════════════════════════════════════════════════
//  MONKEY  — hangs upright by hands from branch
// ════════════════════════════════════════════════════════════════
static int   monkeyTreeIdx = 1;
static float monkeyX, monkeyY;
static float monkeyJumpX, monkeyJumpY;
static bool  monkeyJumping = false;
static float monkeyJumpT   = 0.0f;

static void drawMonkeyAt(float wx,float wy,float t){
    float swingAngle = sinf(t*1.8f)*0.32f;

    glPushMatrix();
    glTranslatef(wx,wy,0);
    glRotatef(swingAngle*180.0f/PI,0,0,1);
    glRotatef(180.0f,0,0,1);

    glColor3f(0.55f,0.32f,0.10f);
    drawCircle(-6,0,5); drawCircle(6,0,5);

    glColor3f(0.45f,0.25f,0.08f);
    drawLine(-6,0,-10,-18); drawLine(6,0,10,-18);

    float bodyScale=0.92f+0.08f*sinf(t*3.2f);
    glPushMatrix();
    glTranslatef(0,-34,0);
    glScalef(bodyScale,bodyScale,1.0f);
    glColor3f(0.50f,0.28f,0.08f); fillEllipse(0,0,13,16);
    glColor3f(0.65f,0.42f,0.16f); fillEllipse(0,4,7,9);
    glPopMatrix();

    float armSwing=sinf(t*1.8f+PI)*22.0f;
    glColor3f(0.45f,0.25f,0.08f);
    drawLine(-10,-18,(int)(-20+armSwing),-28);
    drawLine((int)(-20+armSwing),-28,(int)(-24+armSwing),-38);
    glColor3f(0.55f,0.32f,0.10f);
    drawCircle((int)(-24+armSwing),-40,4);

    float legSwing=sinf(t*1.8f)*16.0f;
    glColor3f(0.45f,0.25f,0.08f);
    drawLine(-8,-46,(int)(-12+legSwing),-60);
    drawLine((int)(-12+legSwing),-60,(int)(-12+legSwing),-74);
    drawLine(8,-46,(int)(12-legSwing),-60);
    drawLine((int)(12-legSwing),-60,(int)(12-legSwing),-74);
    glColor3f(0.55f,0.32f,0.10f);
    drawCircle((int)(-12+legSwing),-76,4);
    drawCircle((int)(12-legSwing),-76,4);

    glColor3f(0.50f,0.28f,0.08f); fillCircle(0,-65,13);
    glColor3f(0.72f,0.52f,0.24f); fillEllipse(0,-62,9,7);
    glColor3f(0.06f,0.03f,0.01f);
    drawCircle(-5,-68,3); drawCircle(5,-68,3);
    glColor3f(1,1,1);
    drawCircle(-4,-67,1); drawCircle(6,-67,1);
    glColor3f(0.50f,0.28f,0.08f);
    fillCircle(-14,-64,6); fillCircle(14,-64,6);
    glColor3f(0.72f,0.46f,0.20f);
    fillCircle(-14,-64,3); fillCircle(14,-64,3);

    glColor3f(0.45f,0.25f,0.08f);
    float tang=-45.0f, tx2=10.0f, ty2=-34.0f;
    for(int i=0;i<8;i++){
        float nx=tx2+cosf(tang*PI/180.0f)*7.5f;
        float ny=ty2+sinf(tang*PI/180.0f)*7.5f;
        drawLine((int)tx2,(int)ty2,(int)nx,(int)ny);
        tang-=25.0f; tx2=nx; ty2=ny;
    }

    glPopMatrix();
}

// ════════════════════════════════════════════════════════════════
//  THICKET  (no triangle drawn inside — triangle is separate)
// ════════════════════════════════════════════════════════════════
static float thicketX=820.0f;

struct ThicketPiece {
    float x,y,vx,vy,angle,spin,scale,r,g,b;
    bool on;
};
static ThicketPiece thicketPieces[12];
static bool thicketCollapsed=false;

static void spawnThicketCollapse(float tx){
    float cx=tx+65.0f, cy=185.0f;
    for(int i=0;i<12;i++){
        float a=(float)i/12.0f*2.0f*PI+0.2f;
        float spd=3.5f+4.0f*((float)(i%3)/3.0f);
        float gr=0.10f+0.12f*(float)(i%4)/4.0f;
        float gg=0.22f+0.10f*(float)(i%3)/3.0f;
        thicketPieces[i]={
            cx+cosf(a)*20.0f, cy+sinf(a)*20.0f,
            cosf(a)*spd*(0.6f+0.4f*sinf(i*1.3f)),
            sinf(a)*spd*(0.6f+0.4f*cosf(i*1.7f))+1.5f,
            (float)i*0.52f,
            (sinf(i*1.1f)>0?1.0f:-1.0f)*0.09f,
            1.0f, gr, gg, 0.04f, true
        };
    }
    thicketCollapsed=true;
}

static void updateThicketPieces(){
    for(auto& p:thicketPieces){
        if(!p.on) continue;
        p.x+=p.vx; p.y+=p.vy;
        p.vy-=0.08f; p.vx*=0.96f;
        p.angle+=p.spin; p.scale*=0.984f;
        if(p.scale<0.05f||p.y<-30.0f) p.on=false;
    }
}

static void drawThicketPieces(){
    for(auto& p:thicketPieces){
        if(!p.on) continue;
        glPushMatrix();
        glTranslatef(p.x,p.y,0);
        glRotatef(p.angle*180.0f/PI,0,0,1);
        glScalef(p.scale,p.scale,1);
        glColor3f(p.r,p.g,p.b);
        glBegin(GL_POLYGON);
        glVertex2f(-14,-8); glVertex2f(0,-16); glVertex2f(14,-8);
        glVertex2f(10,10);  glVertex2f(-10,10);
        glEnd();
        glColor3f(p.r*0.6f,p.g*0.6f,p.b*0.6f);
        drawLine(-14,-8,0,-16); drawLine(0,-16,14,-8);
        drawLine(14,-8,10,10);  drawLine(10,10,-10,10);
        drawLine(-10,10,-14,-8);
        glPopMatrix();
    }
}

// drawThicket — NO triangle drawn here (triangle is separate state below)
static void drawThicket(float tx){
    // Bramble stems (Bresenham)
    glColor3f(0.20f,0.28f,0.06f);
    for(int i=0;i<10;i++){
        float sx=tx+i*14.0f;
        float ht=85.0f+28.0f*sinf(i*1.4f);
        drawLine((int)sx,122,(int)(sx+sinf(i*0.9f)*8),(int)(122+(int)ht));
        float my=(122+ht)*0.55f;
        drawLine((int)(sx-12),(int)my,(int)(sx+12),(int)(my+8));
    }
    glColor3f(0.16f,0.24f,0.05f);
    for(int i=0;i<6;i++){
        float sx=tx+i*22.0f;
        drawLine((int)sx,122,(int)(sx+50),(int)(122+125));
        drawLine((int)(sx+10),122,(int)(sx-40),(int)(122+105));
    }
    // Thorn polygons (S-H clipped)
    glColor3f(0.30f,0.20f,0.04f);
    for(int i=0;i<12;i++){
        float px=tx+i*11.0f+5.0f;
        float py=132.0f+sinf(i*2.1f)*45.0f;
        float sz=6.0f+3.0f*sinf(i*1.3f);
        float rot=(float)i*0.55f;
        std::vector<Pt2> thorn={
            {px+cosf(rot)*sz,           py+sinf(rot)*sz},
            {px+cosf(rot+PI/2)*sz*0.4f, py+sinf(rot+PI/2)*sz*0.4f},
            {px+cosf(rot+PI)*sz,        py+sinf(rot+PI)*sz},
            {px+cosf(rot-PI/2)*sz*0.4f, py+sinf(rot-PI/2)*sz*0.4f},
        };
        drawPoly(shClip(thorn));
    }
    // Main bramble mass (scan-line fill polygon)
    glColor3f(0.14f,0.22f,0.04f);
    glBegin(GL_POLYGON);
    glVertex2f(tx-5,122);   glVertex2f(tx+135,122); glVertex2f(tx+130,172);
    glVertex2f(tx+110,208); glVertex2f(tx+70,226);  glVertex2f(tx+30,212);
    glVertex2f(tx,188);     glVertex2f(tx-5,152);
    glEnd();
}

// ════════════════════════════════════════════════════════════════
//  BLUE TRIANGLE  — hidden in bush, revealed after collapse,
//  floats up, star collects it, orbits star during PH_RISE
//
//  States:
//    triHidden   — inside bush (not drawn separately)
//    triFloating — bush has collapsed, triangle floats upward
//    triCollected — star has touched it, now orbits star
// ════════════════════════════════════════════════════════════════
enum TriState { TRI_HIDDEN=0, TRI_FLOATING, TRI_COLLECTED };
static TriState triState    = TRI_HIDDEN;
static float    triX        = 0.0f;  // world position (floating)
static float    triY        = 0.0f;
static float    triOrbit    = 0.0f;  // orbit angle when collected
static float    triAlpha    = 0.0f;  // fades in on reveal
static float    triScale    = 1.0f;  // pulse scale

// Draw the triangle at a given world position (filled + outline + glow)
static void drawTriangleAt(float cx,float cy,float sz,float alpha){
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    // Outer glow halo (Midpoint Circle — 8-way)
    glColor4f(0.25f,0.55f,1.0f,alpha*0.25f);
    drawCircle((int)cx,(int)cy,(int)(sz*1.5f));
    // Filled triangle — apex UP (scan-line fill)
    glColor4f(0.15f,0.45f,1.0f,alpha);
    glBegin(GL_TRIANGLES);
    glVertex2f(cx,          cy+sz);          // top apex
    glVertex2f(cx-sz*0.86f, cy-sz*0.50f);   // bottom-left
    glVertex2f(cx+sz*0.86f, cy-sz*0.50f);   // bottom-right
    glEnd();
    // Inner lighter core (scan-line fill layered)
    glColor4f(0.50f,0.75f,1.0f,alpha*0.65f);
    glBegin(GL_TRIANGLES);
    glVertex2f(cx,          cy+sz*0.52f);
    glVertex2f(cx-sz*0.45f, cy-sz*0.26f);
    glVertex2f(cx+sz*0.45f, cy-sz*0.26f);
    glEnd();
    // Outline (Bresenham)
    glColor4f(0.80f,0.92f,1.0f,alpha);
    drawLine((int)cx,          (int)(cy+sz),
             (int)(cx-sz*0.86f),(int)(cy-sz*0.5f));
    drawLine((int)(cx-sz*0.86f),(int)(cy-sz*0.5f),
             (int)(cx+sz*0.86f),(int)(cy-sz*0.5f));
    drawLine((int)(cx+sz*0.86f),(int)(cy-sz*0.5f),
             (int)cx,           (int)(cy+sz));
    // White glint
    glColor4f(1.0f,1.0f,1.0f,alpha*0.70f);
    fillCircle(cx, cy+sz*0.25f, sz*0.18f);
    glDisable(GL_BLEND);
}

static void drawBlueTriangle(float starWX,float starWY){
    if(triState!=TRI_COLLECTED) return;
    // Orbiting the star — composite T × R × S
    float ox=starWX + cosf(triOrbit)*50.0f;
    float oy=starWY + sinf(triOrbit)*28.0f;
    glPushMatrix();
    glTranslatef(ox,oy,0);                          // T — orbit pos
    glRotatef(triOrbit*180.0f/PI, 0,0,1);           // R — face along orbit
    glScalef(triScale,triScale,1.0f);               // S — pulse
    drawTriangleAt(0,0, 13.0f, triAlpha);
    glPopMatrix();
}

// ════════════════════════════════════════════════════════════════
//  LEAVES  (burst particles — composite T×R×S)
// ════════════════════════════════════════════════════════════════
struct Leaf { float x,y,vx,vy,angle,spin,sx,sy; bool on; };
static Leaf leaves[22];

static void spawnLeaves(float ox,float oy){
    for(int i=0;i<22;i++){
        float a=(float)i/22.0f*2.0f*PI;
        float spd=2.5f+4.5f*fabsf(sinf(i*1.9f));
        leaves[i]={ox,oy,
            cosf(a)*spd*(0.5f+fabsf(sinf(i*2.3f))),
            sinf(a)*spd*(0.5f+fabsf(cosf(i*1.7f))),
            (float)i*0.45f,(sinf(i*1.1f)>0?1.0f:-1.0f)*0.12f,
            0.9f+sinf(i*2.1f)*0.4f,0.9f+cosf(i*1.8f)*0.4f,true};
    }
}
static void updateLeaves(){
    for(auto& lf:leaves){
        if(!lf.on) continue;
        lf.x+=lf.vx; lf.y+=lf.vy;
        lf.vy-=0.12f; lf.vx*=0.97f;
        lf.angle+=lf.spin;
        lf.sx*=0.993f; lf.sy*=0.993f;
        if(lf.sx<0.05f||lf.y<-20.0f) lf.on=false;
    }
}
static void drawLeaves(){
    for(auto& lf:leaves){
        if(!lf.on) continue;
        glPushMatrix();
        glTranslatef(lf.x,lf.y,0);
        glRotatef(lf.angle*180.0f/PI,0,0,1);
        glScalef(lf.sx,lf.sy,1);
        glColor3f(0.22f,0.60f,0.08f);
        glBegin(GL_QUADS);
        glVertex2f(-7,-4); glVertex2f(7,-4);
        glVertex2f(7,4);   glVertex2f(-7,4);
        glEnd();
        glColor3f(0.14f,0.40f,0.04f);
        drawLine(-6,0,6,0); drawLine(0,0,4,3); drawLine(0,0,4,-3);
        glPopMatrix();
    }
}

// ════════════════════════════════════════════════════════════════
//  BOUNCE RIPPLE  (Midpoint Circle expand)
// ════════════════════════════════════════════════════════════════
struct BounceRipple { float x,y,r,alpha; bool on; };
static BounceRipple bounceRipples[4];

static void triggerBounce(float bx,float by){
    for(int i=0;i<4;i++)
        bounceRipples[i]={bx,by,(float)(i*6+4),0.80f-(float)i*0.12f,true};
}
static void updateBounceRipples(){
    for(auto& r:bounceRipples){
        if(!r.on) continue;
        r.r+=1.8f; r.alpha-=0.014f;
        if(r.alpha<=0) r.on=false;
    }
}
static void drawBounceRipples(){
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    for(auto& r:bounceRipples){
        if(!r.on) continue;
        glColor4f(0.22f,0.70f,0.12f,r.alpha);
        drawCircle((int)r.x,(int)r.y,(int)r.r);
    }
    glDisable(GL_BLEND);
}

// ════════════════════════════════════════════════════════════════
//  STAR STATE
// ════════════════════════════════════════════════════════════════
static float starX=200,starY=520;
static float starSX=1,starSY=1;
static float starVY=0;
static StarFace starFace;
static float flashAlpha=0;
static bool  ended=false;
static bool  leavesSprung=false;
static float riseVY=0,riseAcc=0;

// ════════════════════════════════════════════════════════════════
//  INIT
// ════════════════════════════════════════════════════════════════
void scene3_init(){
    phase=PH_FALL; phTimer=0; gTimer=0;
    starX=200; starY=520;
    starSX=1.0f; starSY=1.0f; starVY=0;
    starFace=exprScared();
    flashAlpha=0; ended=false; leavesSprung=false;
    riseVY=0; riseAcc=0;
    thicketX=820.0f;
    thicketCollapsed=false;
    for(auto& p:thicketPieces) p.on=false;
    sunAngle=0.0f;

    // Triangle starts hidden inside the bush
    triState=TRI_HIDDEN;
    triX=0; triY=0;
    triOrbit=0.0f; triAlpha=0.0f; triScale=1.0f;

    butterflyX=700.0f; butterflyY=280.0f; butterflyAngle=0.0f;

    monkeyTreeIdx=1;
    monkeyX=treeHangX(1);
    monkeyY=treeHangY(1);
    monkeyJumpX=monkeyX;
    monkeyJumpY=treeHangY(1);
    monkeyJumping=false; monkeyJumpT=0.0f;

    clouds[0]={120,520,0.28f,1.0f};
    clouds[1]={380,545,0.20f,0.80f};
    clouds[2]={600,530,0.24f,0.90f};
    clouds[3]={750,515,0.18f,0.70f};

    float bxs[]={650,700,730,680,720};
    float bys[]={530,545,520,510,535};
    float bps[]={0.0f,1.2f,2.4f,3.6f,4.8f};
    float bsp[]={0.65f,0.80f,0.55f,0.72f,0.60f};
    for(int i=0;i<5;i++) birds[i]={bxs[i],bys[i],bsp[i],bps[i]};

    for(auto& lf:leaves) lf.on=false;
    for(auto& r :bounceRipples) r.on=false;
}

// ════════════════════════════════════════════════════════════════
//  DISPLAY
// ════════════════════════════════════════════════════════════════
void scene3_display(){
    float t    =gTimer*0.016f;
    float sway =sinf(t*1.3f)*0.12f;
    float shear=sinf(t*1.5f)*0.05f;

    drawSkyBg();
    drawSun(695,530);
    drawClouds();
    drawBirds(t);
    drawForest(sway);
    drawMonkeyAt(monkeyX,monkeyY,t);
    drawGround();
    drawGrassRow(shear);
    drawButterfly(butterflyX,butterflyY,t,0.4f);

    // Thicket (only while not collapsed)
    if(phase>=PH_THICKET && !thicketCollapsed) drawThicket(thicketX);

    // Thicket collapse flying pieces
    drawThicketPieces();

    // Blue triangle (floating or orbiting)
    drawBlueTriangle(starX,starY);

    drawBounceRipples();
    drawLeaves();

    // Main star — T and S only, no rotation
    glPushMatrix();
    glTranslatef(starX,starY,0);
    glScalef(starSX,starSY,1.0f);
    drawStarFace(starFace);
    glPopMatrix();

    if(flashAlpha>0){
        glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
        glColor4f(1,1,1,flashAlpha);
        glBegin(GL_QUADS);
        glVertex2i(0,0);glVertex2i(800,0);glVertex2i(800,600);glVertex2i(0,600);
        glEnd();
        glDisable(GL_BLEND);
    }
}

// ════════════════════════════════════════════════════════════════
//  UPDATE
// ════════════════════════════════════════════════════════════════
static int monkeyJumpClock = 0;

void scene3_update(int){
    if(ended) return;
    gTimer++; phTimer++;
    float t=gTimer*0.016f;

    auto nextPhase=[&]{ phase=(Phase)((int)phase+1); phTimer=0; };
    auto lerp=[](float a,float b,float s){ return a+(b-a)*s; };

    sunAngle += 0.008f;

    for(auto& c:clouds){
        c.x -= c.speed;
        if(c.x < -120.0f) c.x = 920.0f;
    }
    for(auto& b:birds){
        b.x -= b.speed*0.8f;
        if(b.x < -60.0f) b.x = 860.0f;
    }

    butterflyAngle += 0.012f;
    butterflyX = 400.0f + cosf(butterflyAngle)*260.0f;
    butterflyY = 320.0f + sinf(butterflyAngle*2.0f)*55.0f;

    // Monkey jump
    monkeyJumpClock++;
    if(monkeyJumpClock >= 180 && !monkeyJumping){
        int nextIdx=(monkeyTreeIdx+1)%7;
        monkeyJumpX=treeHangX(nextIdx);
        monkeyJumpY=treeHangY(nextIdx);
        monkeyJumping=true;
        monkeyJumpT=0.0f;
        monkeyTreeIdx=nextIdx;
        monkeyJumpClock=0;
    }
    if(monkeyJumping){
        monkeyJumpT += 0.025f;
        if(monkeyJumpT>=1.0f){
            monkeyJumpT=1.0f; monkeyJumping=false;
            monkeyX=monkeyJumpX; monkeyY=monkeyJumpY;
        } else {
            float prevX=treeHangX((monkeyTreeIdx+6)%7);
            float prevY=treeHangY((monkeyTreeIdx+6)%7);
            monkeyX=lerp(prevX,monkeyJumpX,monkeyJumpT);
            float arcY=lerp(prevY,monkeyJumpY,monkeyJumpT);
            float arc=60.0f*4.0f*monkeyJumpT*(1.0f-monkeyJumpT);
            monkeyY=arcY+arc;
        }
    }

    updateBounceRipples();
    updateLeaves();
    updateThicketPieces();

    // ── Triangle orbit update (only when collected) ──────────
    if(triState==TRI_COLLECTED){
        triOrbit += 0.045f;
        triScale  = 0.85f + 0.15f*sinf(gTimer*0.12f);
        if(phase==PH_RISE && flashAlpha>0.5f)
            triAlpha = lerp(triAlpha, 0.0f, 0.06f);
    }

    // ── PH_FALL ───────────────────────────────────────────────
    if(phase==PH_FALL){
        if(phTimer<80){
            starVY -= 1.8f;
            starY  += starVY*0.016f*55.0f;
            starSX=lerp(starSX,1.0f,0.05f);
            starSY=lerp(starSY,1.0f,0.05f);
            if(starY<=165.0f){
                starY=165.0f; starVY=0;
                starSX=1.9f; starSY=0.38f;
                triggerBounce(starX,165.0f);
            }
        } else if(phTimer<130){
            starSX=lerp(starSX,0.78f,0.10f);
            starSY=lerp(starSY,1.35f,0.10f);
            starY =lerp(starY, 185.0f,0.12f);
        } else if(phTimer<180){
            starSX=lerp(starSX,1.0f,0.08f);
            starSY=lerp(starSY,1.0f,0.08f);
            starY =lerp(starY, 165.0f,0.10f);
        } else {
            float bounce=sinf((phTimer-180)*0.10f)*18.0f;
            starY =165.0f+fabsf(bounce);
            starSX=1.0f+fabsf(bounce)*0.005f;
            starSY=1.0f-fabsf(bounce)*0.008f;
            if(phTimer>270) nextPhase();
        }
        starFace=exprScared();
    }

    // ── PH_ROLL ───────────────────────────────────────────────
    else if(phase==PH_ROLL){
        starX += 1.8f;
        if(starX>650.0f) starX=650.0f;
        starY=lerp(starY,165.0f,0.06f);
        starSX=1.0f; starSY=1.0f;
        if(phTimer<200)      starFace=exprScared();
        else if(phTimer<450) starFace=exprSad();
        else if(phTimer<700) starFace=exprNeutral();
        else                 starFace=exprHappy();
        if(phTimer>900) nextPhase();
    }

    // ── PH_THICKET ────────────────────────────────────────────
    else if(phase==PH_THICKET){
        thicketX=lerp(thicketX,460.0f,0.022f);
        float tgtX=thicketX-75.0f;
        if(tgtX<320.0f) tgtX=320.0f;
        starX=lerp(starX,tgtX,0.018f);
        starY=lerp(starY,165.0f,0.06f);
        starSX=1.0f; starSY=1.0f;
        if(phTimer<200)      starFace=exprHappy();
        else if(phTimer<400) starFace=exprNeutral();
        else if(phTimer<600) starFace=exprBored();
        else                 starFace=exprScared();
        if(phTimer>900) nextPhase();
    }

    // ── PH_CHARGE ─────────────────────────────────────────────
    // Anticipation squash, then charges into thicket
    else if(phase==PH_CHARGE){
        // Anticipation squash only — no horizontal movement
        if(phTimer<40){
            starSX=lerp(starSX,1.5f,0.10f);
            starSY=lerp(starSY,0.55f,0.10f);
            starFace=exprScared();
        } else {
            starSX=lerp(starSX,1.0f,0.08f);
            starSY=lerp(starSY,1.0f,0.08f);
            starFace=exprDetermined();
        }
        // starX never changes — star stays in place
        if(phTimer>120) nextPhase();
    }

    // ── PH_BURST ──────────────────────────────────────────────
    // Bush collapses, triangle instantly appears orbiting the star,
    // star scale resets cleanly, then both rise together.
    else if(phase==PH_BURST){
        if(phTimer==1){
            spawnLeaves(thicketX+65.0f, 185.0f);
            spawnThicketCollapse(thicketX);
            leavesSprung=true;
            // Reset scale cleanly — no shear, no distortion
            starSX=1.0f; starSY=1.0f;
            // Triangle instantly collected — orbiting the star
            triState = TRI_COLLECTED;
            triAlpha = 1.0f;
            triOrbit = 0.0f;
            triScale = 1.0f;
            starFace = exprExcited();
            riseVY   = 0.0f;
            riseAcc  = 0.0f;
        }

        starSX=1.0f; starSY=1.0f;  // hold scale at normal — no distortion

        // Gentle rise — slow enough that the triangle is clearly visible
        riseVY += 0.06f;
        starY  += riseVY;

        starFace=exprExcited();

        if(phTimer>600) nextPhase();
    }

    // ── PH_RISE ───────────────────────────────────────────────
    else if(phase==PH_RISE){
        if(phTimer==1){
            riseAcc=0;
            starFace=exprExcited();
        }
        riseVY += 0.10f;
        starY  += riseVY;
        // Keep scale clean — no distortion
        starSX=1.0f; starSY=1.0f;
        starFace=exprExcited();

        if((starY>590.0f||phTimer>500) && flashAlpha<0.01f)
            flashAlpha=0.01f;
        if(flashAlpha>=0.01f){
            flashAlpha+=0.045f;
            if(flashAlpha>=1.0f && !ended){
                ended=true;
                triggerSceneEnd();
            }
        }
    }
}