/*  scene4.cpp  —  "The City"
    Duration : ~60s at 60fps (3600 frames)

    Story: Star descends into a glowing city of lights → amazed by the
    skyline and neon signs → tempted to stay by lost stars drifting
    around the streets → inner conflict → chooses to climb on →
    squashes with determination and rockets upward → flash → scene 5

    Phases  (frames @ 60fps)
    ────────────────────────
    PH_DESCEND   0–400    star falls from sky into city, lands on road  (6.7s)
    PH_EXPLORE   400–1400 star slides right, amazed by buildings,
                          lost stars drift nearby, lamp posts flicker   (16.7s)
    PH_TEMPTED   1400–2200 lost stars swarm star, conflict begins        (13.3s)
    PH_DECIDE    2200–2800 star pushes lost stars away, determined       (10s)
    PH_LAUNCH    2800–3600 squash anticipation → rocket upward → flash   (13.3s)

    Lecture concepts used
    ─────────────────────
    Drawing   : Bresenham line (building outlines, road markings, lamp
                posts, antenna, window frames, power lines, star paths)
                Midpoint circle 8-way (lamp halos, lost star bodies,
                neon sign circles, wheel dots, window arcs, particle dots)
    Filling   : Scan-line GL_POLYGON (buildings, road, sky gradient,
                neon sign bodies, car shapes, billboard, taxi)
                Flood fill concept (window glow — iterative 8-connected
                fill simulation, each window floods with random colour)
    Transform : Translation (star sliding along road, lost stars drifting,
                cars driving, sign scroll, particles)
                Scaling (lamp flicker — scale of halo each frame,
                star squash & stretch on bounce/launch, neon pulse)
                Reflection matrix (building mirrored across y-axis for
                symmetric skyline, car reflection on road surface)
                Composite T×R×S (lost star orbit, particle burst, taxi
                beacon spin)
    Clipping  : Cohen-Sutherland line (power lines & building edge lines
                clipped to city viewport 50,80,750,580)
                Viewport mapping (mini-map in corner — maps world coords
                to a 120×80 viewport inset at bottom-right)
    Animation : Double buffer (window blink — each window has a random
                blink timer flipping on/off each period),
                Squash & stretch (star lands, squashes wide, then
                stretches tall on launch),
                Anticipation (pre-launch crouch squash),
                Follow-through (lost stars scatter on push),
                Periodic motion (lamp flicker, neon pulse, car loop,
                lost star orbit, sign scroll)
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
    PH_DESCEND=0, PH_EXPLORE, PH_LAUNCH
};
static Phase phase   = PH_DESCEND;
static int   phTimer = 0;
static int   gTimer  = 0;

// ════════════════════════════════════════════════════════════════
//  COHEN-SUTHERLAND  (power lines & antenna lines clipped to
//  city viewport: xMin=50, yMin=80, xMax=750, yMax=580)
// ════════════════════════════════════════════════════════════════
static const float CS_XMIN=50,CS_YMIN=80,CS_XMAX=750,CS_YMAX=580;
typedef int CSCode;
static CSCode csCode(float x,float y){
    CSCode c=0;
    if(x<CS_XMIN) c|=1; else if(x>CS_XMAX) c|=2;
    if(y<CS_YMIN) c|=4; else if(y>CS_YMAX) c|=8;
    return c;
}
static bool cohenSutherland(float&x0,float&y0,float&x1,float&y1){
    CSCode c0=csCode(x0,y0),c1=csCode(x1,y1);
    while(true){
        if(!(c0|c1)) return true;          // trivial accept
        if(c0&c1)    return false;         // trivial reject
        CSCode co=c0?c0:c1;
        float x,y;
        float dx=x1-x0,dy=y1-y0;
        if(co&8){ x=x0+dx*(CS_YMAX-y0)/dy; y=CS_YMAX; }
        else if(co&4){ x=x0+dx*(CS_YMIN-y0)/dy; y=CS_YMIN; }
        else if(co&2){ y=y0+dy*(CS_XMAX-x0)/dx; x=CS_XMAX; }
        else         { y=y0+dy*(CS_XMIN-x0)/dx; x=CS_XMIN; }
        if(co==c0){ x0=x;y0=y;c0=csCode(x0,y0); }
        else      { x1=x;y1=y;c1=csCode(x1,y1); }
    }
}

// Helper: draw a Bresenham line after Cohen-Sutherland clip
static void csLine(float x0,float y0,float x1,float y1){
    if(cohenSutherland(x0,y0,x1,y1))
        drawLine((int)x0,(int)y0,(int)x1,(int)y1);
}

// (viewport mini-map removed)

// ════════════════════════════════════════════════════════════════
//  NIGHT SKY BACKGROUND  (scan-line fill gradient)
// ════════════════════════════════════════════════════════════════
static void drawCityBg(){
    // Night sky — deep blue-purple gradient (scan-line fill quads)
    float skyC[5][3]={
        {0.02f,0.02f,0.10f},
        {0.03f,0.03f,0.15f},
        {0.05f,0.04f,0.18f},
        {0.07f,0.05f,0.20f},
        {0.08f,0.06f,0.18f},
    };
    for(int i=0;i<5;i++){
        int y0=(int)(95+i*101), y1=y0+101;
        glColor3f(skyC[i][0],skyC[i][1],skyC[i][2]);
        glBegin(GL_QUADS);
        glVertex2i(0,y0); glVertex2i(800,y0);
        glVertex2i(800,y1); glVertex2i(0,y1);
        glEnd();
    }
    // Sky glow above horizon — city light pollution
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(0.60f,0.22f,0.70f,0.12f);
    glBegin(GL_QUADS);
    glVertex2i(0,95); glVertex2i(800,95);
    glVertex2i(800,220); glVertex2i(0,220);
    glEnd();
    glDisable(GL_BLEND);

    // Sky stars — dense field, 80 stars (Midpoint Circle 8-way, per-star twinkle)
    for(int i=0;i<80;i++){
        float sx=fmodf(fabsf(sinf((float)i*137.508f))*800.0f, 800.0f);
        float sy=220.0f+fmodf(fabsf(cosf((float)i*97.314f))*370.0f, 370.0f);
        float tw=0.30f+0.70f*fabsf(sinf(gTimer*0.028f+i*1.247f));
        int   sz=(int)(1.0f+fmodf(fabsf(sinf(i*53.17f)),2.2f));
        int   tint=i%5;
        if(tint==0)      glColor3f(tw,tw*0.85f,tw*0.60f);
        else if(tint==1) glColor3f(tw*0.75f,tw*0.85f,tw);
        else             glColor3f(tw,tw,tw);
        drawCircle((int)sx,(int)sy,sz);
        // Bright stars get a tiny cross flare (Bresenham)
        if(sz>=2 && tw>0.85f){
            glColor3f(tw*0.50f,tw*0.50f,tw*0.40f);
            drawLine((int)sx-3,(int)sy,(int)sx+3,(int)sy);
            drawLine((int)sx,(int)sy-3,(int)sx,(int)sy+3);
        }
    }
}

// ════════════════════════════════════════════════════════════════
//  ROAD  (scan-line fill + Bresenham markings)
// ════════════════════════════════════════════════════════════════
static void drawRoad(){
    // Road surface (scan-line fill)
    glColor3f(0.18f,0.18f,0.20f);
    glBegin(GL_QUADS);
    glVertex2i(0,0); glVertex2i(800,0);
    glVertex2i(800,95); glVertex2i(0,95);
    glEnd();
    // Kerb line (Bresenham)
    glColor3f(0.55f,0.55f,0.60f);
    drawLine(0,92,800,92);
    // Dashed centre line (Bresenham)
    glColor3f(0.85f,0.80f,0.10f);
    for(int x=0;x<800;x+=60){
        int dash=fmodf((float)x+gTimer*0.8f,60.0f)<35?(int)(x+gTimer*0.8f)%800:x;
        drawLine(x,46,x+30,46);
    }
    // Road edge lane marks (Bresenham)
    glColor3f(0.75f,0.75f,0.80f);
    drawLine(0,88,800,88);
    drawLine(0,6,800,6);
    // Manhole circle (Midpoint Circle — 8-way)
    glColor3f(0.28f,0.28f,0.32f);
    drawCircle(380,48,18); drawCircle(380,48,14);
    // Cross-hatch on manhole (Bresenham)
    glColor3f(0.32f,0.32f,0.36f);
    csLine(362,48,398,48); csLine(380,30,380,66);
}

// ════════════════════════════════════════════════════════════════
//  WINDOW BLINK STATE  (double-buffer blink concept)
//  Each window has an independent random-period blink timer.
//  "Flood fill concept" — each window rect is filled uniformly
//  with its current on-colour (simulating flood-fill of the room).
// ════════════════════════════════════════════════════════════════
struct WinState {
    bool on;
    int  period;   // blink period in frames
    int  phase;    // phase offset
    float r,g,b;   // warm glow colour when on
};
static const int MAX_WINDOWS = 120;
static WinState wins[MAX_WINDOWS];
static int      numWins = 0;

static void registerWindow(int idx,bool startOn,int period,int ph,
                            float r,float g,float b){
    if(idx>=MAX_WINDOWS) return;
    wins[idx]={startOn,period,ph,r,g,b};
    if(idx+1>numWins) numWins=idx+1;
}
static bool winOn(int idx){
    if(idx>=numWins) return false;
    // double-buffer blink: on for first half of period, off for second
    int frame=(gTimer+wins[idx].phase)%wins[idx].period;
    return frame < wins[idx].period/2;
}

// ════════════════════════════════════════════════════════════════
//  BUILDINGS
//  drawBuilding: fills a rect, adds windows (flood fill concept),
//  outlines with Bresenham, optionally mirrors with reflection.
// ════════════════════════════════════════════════════════════════
struct Building {
    float x,y,w,h;
    float r,g,b;          // wall colour
    int   winBase;        // starting index in wins[]
    int   winCols,winRows;
    bool  hasAntenna;
    bool  hasSign;
    float signR,signG,signB;
    const char* signText; // ignored in GL — just visual rect
};
static Building buildings[6];
static int winCounter=0;

static void initBuildings(){
    winCounter=0;
    // Building data: x,  y(base), w,   h,   wallR,  wallG,  wallB
    float bd[6][7]={
        { 60, 95,  90, 310, 0.08f,0.09f,0.18f},
        {180, 95, 100, 370, 0.09f,0.08f,0.20f},
        {305, 95, 110, 420, 0.07f,0.08f,0.22f},  // tallest centre
        {445, 95,  90, 360, 0.10f,0.08f,0.18f},
        {560, 95,  95, 330, 0.08f,0.10f,0.19f},
        {675, 95,  85, 290, 0.09f,0.08f,0.17f},
    };
    bool ant[]={false,true,true,false,true,false};
    bool sgn[]={false,false,true,false,false,true};  // building 0: no red sign
    float sc[6][3]={{},{},{0.15f,0.60f,1.0f},{},{},{0.90f,0.80f,0.10f}};

    for(int i=0;i<6;i++){
        buildings[i].x=bd[i][0]; buildings[i].y=bd[i][1];
        buildings[i].w=bd[i][2]; buildings[i].h=bd[i][3];
        buildings[i].r=bd[i][4]; buildings[i].g=bd[i][5]; buildings[i].b=bd[i][6];
        buildings[i].hasAntenna=ant[i];
        buildings[i].hasSign=sgn[i];
        buildings[i].signR=sc[i][0]; buildings[i].signG=sc[i][1]; buildings[i].signB=sc[i][2];
        buildings[i].winBase=winCounter;

        // Grid of windows: cols and rows based on building size
        int cols=(int)(bd[i][2]/22); if(cols<2)cols=2;
        int rows=(int)(bd[i][3]/28); if(rows<3)rows=3;
        buildings[i].winCols=cols;
        buildings[i].winRows=rows;

        // Register each window with random blink
        for(int r=0;r<rows;r++){
            for(int c=0;c<cols;c++){
                int idx=winCounter++;
                if(idx>=MAX_WINDOWS) break;
                // warm amber, cool blue, or green — variety
                float wr,wg,wb;
                int col_type=(idx*7+r*3+c*5)%3;
                if(col_type==0){wr=1.0f;  wg=0.82f;wb=0.30f;}  // amber
                else if(col_type==1){wr=0.35f;wg=0.70f;wb=1.0f;}  // blue
                else {wr=0.40f;wg=1.0f;wb=0.55f;}                  // green
                int period=40+(idx*13+r*7+c*11)%80;  // 40-120 frames
                int ph=(idx*31+r*17)%period;
                registerWindow(idx,(ph%2==0),period,ph,wr,wg,wb);
            }
        }
    }
}

static void drawBuilding(const Building& b,float sway){
    float x=b.x,y=b.y,w=b.w,h=b.h;
    float tx=b.x+w*0.5f;  // top centre for antenna

    // Main wall (scan-line fill polygon)
    glColor3f(b.r,b.g,b.b);
    glBegin(GL_QUADS);
    glVertex2f(x,y); glVertex2f(x+w,y);
    glVertex2f(x+w,y+h); glVertex2f(x,y+h);
    glEnd();

    // Window flood fill — each cell filled with glow colour
    int cols=b.winCols, rows=b.winRows;
    float wx0=x+6, wy0=y+6;
    float ww=(w-12.0f)/cols, wh=(h-12.0f)/rows;
    for(int r=0;r<rows;r++){
        for(int c=0;c<cols;c++){
            int idx=b.winBase+r*cols+c;
            float wxl=wx0+c*ww+2, wyl=wy0+r*wh+2;
            float wwr=ww-4, wwh=wh-4;
            if(winOn(idx)){
                // Flood fill concept — fill window interior uniformly
                WinState& ws=wins[idx];
                glColor3f(ws.r,ws.g,ws.b);
                glBegin(GL_QUADS);
                glVertex2f(wxl,wyl);      glVertex2f(wxl+wwr,wyl);
                glVertex2f(wxl+wwr,wyl+wwh); glVertex2f(wxl,wyl+wwh);
                glEnd();
                // Window glow bloom (blend)
                glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
                glColor4f(ws.r,ws.g,ws.b,0.10f);
                glBegin(GL_QUADS);
                glVertex2f(wxl-2,wyl-2); glVertex2f(wxl+wwr+2,wyl-2);
                glVertex2f(wxl+wwr+2,wyl+wwh+2); glVertex2f(wxl-2,wyl+wwh+2);
                glEnd();
                glDisable(GL_BLEND);
            } else {
                // Dark window
                glColor3f(0.04f,0.04f,0.08f);
                glBegin(GL_QUADS);
                glVertex2f(wxl,wyl);      glVertex2f(wxl+wwr,wyl);
                glVertex2f(wxl+wwr,wyl+wwh); glVertex2f(wxl,wyl+wwh);
                glEnd();
            }
            // Window frame (Bresenham)
            glColor3f(b.r*0.5f,b.g*0.5f,b.b*0.7f);
            csLine(wxl,wyl,wxl+wwr,wyl);
            csLine(wxl+wwr,wyl,wxl+wwr,wyl+wwh);
            csLine(wxl+wwr,wyl+wwh,wxl,wyl+wwh);
            csLine(wxl,wyl+wwh,wxl,wyl);
        }
    }

    // Building outline (Bresenham — Cohen-Sutherland clipped)
    glColor3f(b.r*0.4f,b.g*0.4f,b.b*0.6f);
    csLine(x,y,x+w,y);   csLine(x+w,y,x+w,y+h);
    csLine(x+w,y+h,x,y+h); csLine(x,y+h,x,y);

    // Antenna (Bresenham — Cohen-Sutherland clipped)
    if(b.hasAntenna){
        float ax=tx, ay=y+h;
        csLine(ax,ay,ax,ay+45);
        // Antenna crossbar
        csLine(ax-12,ay+25,ax+12,ay+25);
        // Blinking red light at top (Midpoint Circle — 8-way)
        bool blink=(gTimer/25)%2==0;
        glColor3f(blink?1.0f:0.30f, 0.05f, 0.05f);
        drawCircle((int)ax,(int)(ay+45),4);
    }

    // Neon sign (scan-line fill rect + Midpoint Circle arcs)
    if(b.hasSign){
        float sy2=y+h*0.60f;
        float pulse=0.70f+0.30f*sinf(gTimer*0.08f);  // scaling — neon pulse
        glColor3f(b.signR*pulse,b.signG*pulse,b.signB*pulse);
        glBegin(GL_QUADS);
        glVertex2f(x+4,sy2); glVertex2f(x+w-4,sy2);
        glVertex2f(x+w-4,sy2+18); glVertex2f(x+4,sy2+18);
        glEnd();
        // Sign border (Midpoint Circle arcs on corners — 8-way)
        glColor3f(b.signR,b.signG,b.signB);
        drawCircle((int)(x+10),(int)(sy2+9),7);
        drawCircle((int)(x+w-10),(int)(sy2+9),7);
        csLine(x+4,sy2,x+w-4,sy2);
        csLine(x+4,sy2+18,x+w-4,sy2+18);
    }

    // Roof ledge (Bresenham)
    glColor3f(b.r*0.6f,b.g*0.6f,b.b*0.8f);
    csLine(x-2,y+h,x+w+2,y+h);
    csLine(x-2,y+h-4,x+w+2,y+h-4);
}

// Reflection of buildings on road surface (reflection matrix — y-axis)
static void drawBuildingReflections(){
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    for(int i=0;i<6;i++){
        Building& b=buildings[i];
        float reflH=b.h*0.22f;
        // Reflection: world-y is mirrored below road y=95
        // Reflected rect: y goes from 95 down by reflH
        glColor4f(b.r,b.g,b.b,0.12f);
        glBegin(GL_QUADS);
        glVertex2f(b.x,   95); glVertex2f(b.x+b.w,   95);
        glVertex2f(b.x+b.w,95-reflH); glVertex2f(b.x,95-reflH);
        glEnd();
        // A few reflected glowing windows (reflection matrix concept)
        glColor4f(0.9f,0.8f,0.3f,0.10f);
        for(int w=0;w<3;w++){
            float wx2=b.x+10.0f+w*(b.w/3.5f);
            float rwy=95.0f-12.0f-w*6.0f;
            glBegin(GL_QUADS);
            glVertex2f(wx2,rwy); glVertex2f(wx2+12,rwy);
            glVertex2f(wx2+12,rwy-8); glVertex2f(wx2,rwy-8);
            glEnd();
        }
    }
    glDisable(GL_BLEND);
}

// ════════════════════════════════════════════════════════════════
//  LAMP POSTS  (Bresenham pole, Midpoint Circle halo,
//              scaling — flicker scale changes each frame)
// ════════════════════════════════════════════════════════════════
struct LampPost { float x; };
static LampPost lamps[2];

static void drawLamp(float lx,float t){
    // Pole (Bresenham — Cohen-Sutherland clipped)
    glColor3f(0.45f,0.45f,0.50f);
    csLine(lx,95,lx,175);
    csLine(lx,175,lx+18,190);
    // Arm
    csLine(lx+18,190,lx+18,196);

    // Lamp head (scan-line fill)
    glColor3f(0.65f,0.65f,0.70f);
    glBegin(GL_QUADS);
    glVertex2f(lx+8,190); glVertex2f(lx+28,190);
    glVertex2f(lx+28,196); glVertex2f(lx+8,196);
    glEnd();

    // Flicker — scaling the halo radius each frame
    float flicker=0.80f+0.20f*fabsf(sinf(t*12.5f+lx*0.1f));
    float haloR=28.0f*flicker;  // S — scale applied to halo size

    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(1.0f,0.90f,0.55f,0.22f*flicker);
    fillCircle(lx+18,196,haloR);           // glow fill (scan-line)
    glColor4f(1.0f,0.92f,0.60f,0.40f*flicker);
    fillCircle(lx+18,196,haloR*0.45f);
    glDisable(GL_BLEND);

    // Halo ring (Midpoint Circle — 8-way)
    glColor3f(0.85f*flicker,0.80f*flicker,0.50f*flicker);
    drawCircle((int)(lx+18),(int)196,(int)haloR);

    // Light cone (Cohen-Sutherland clipped lines)
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(1.0f,0.90f,0.50f,0.06f*flicker);
    for(int i=0;i<8;i++){
        float a=-0.55f+(float)i/7.0f*1.10f;
        csLine(lx+18,196, lx+18+cosf(a)*55, 196-sinf(a)*55);
    }
    glDisable(GL_BLEND);
}

// ════════════════════════════════════════════════════════════════
//  CARS  (scan-line fill, translate loop, Bresenham outlines)
// ════════════════════════════════════════════════════════════════
struct Car { float x,y,speed,r,g,b; };
static Car cars[4];   // cars[3] is the special triangle-carrier (5th vehicle incl. taxi)

static void drawCar(float cx,float cy,float cr,float cg,float cb){
    // Body (scan-line fill)
    glColor3f(cr,cg,cb);
    glBegin(GL_QUADS);
    glVertex2f(cx,cy+6); glVertex2f(cx+55,cy+6);
    glVertex2f(cx+55,cy+24); glVertex2f(cx,cy+24);
    glEnd();
    // Roof (scan-line fill)
    glColor3f(cr*0.85f,cg*0.85f,cb*0.85f);
    glBegin(GL_QUADS);
    glVertex2f(cx+10,cy+24); glVertex2f(cx+44,cy+24);
    glVertex2f(cx+40,cy+36); glVertex2f(cx+14,cy+36);
    glEnd();
    // Car body outline (Bresenham)
    glColor3f(cr*0.4f,cg*0.4f,cb*0.4f);
    drawLine((int)cx,(int)(cy+6),(int)(cx+55),(int)(cy+6));
    drawLine((int)(cx+55),(int)(cy+6),(int)(cx+55),(int)(cy+24));
    drawLine((int)(cx+55),(int)(cy+24),(int)cx,(int)(cy+24));
    drawLine((int)cx,(int)(cy+24),(int)cx,(int)(cy+6));
    // Headlights (Midpoint Circle — 8-way)
    glColor3f(1.0f,0.98f,0.80f);
    drawCircle((int)(cx+52),(int)(cy+12),4);
    drawCircle((int)(cx+52),(int)(cy+20),4);
    // Tail lights
    glColor3f(1.0f,0.10f,0.10f);
    drawCircle((int)(cx+3),(int)(cy+12),3);
    drawCircle((int)(cx+3),(int)(cy+20),3);
    // Wheels (Midpoint Circle — 8-way)
    glColor3f(0.12f,0.12f,0.12f);
    drawCircle((int)(cx+12),(int)(cy+6),7);
    drawCircle((int)(cx+43),(int)(cy+6),7);
    glColor3f(0.55f,0.55f,0.55f);
    drawCircle((int)(cx+12),(int)(cy+6),3);
    drawCircle((int)(cx+43),(int)(cy+6),3);
    // Windows (Bresenham)
    glColor3f(0.30f,0.55f,0.75f);
    glBegin(GL_QUADS);
    glVertex2f(cx+14,cy+25); glVertex2f(cx+28,cy+25);
    glVertex2f(cx+27,cy+34); glVertex2f(cx+15,cy+34);
    glEnd();
    glBegin(GL_QUADS);
    glVertex2f(cx+30,cy+25); glVertex2f(cx+40,cy+25);
    glVertex2f(cx+39,cy+34); glVertex2f(cx+31,cy+34);
    glEnd();
}

// TAXI  (composite T×R×S beacon spin)
static float taxiBeaconAngle=0.0f;
static void drawTaxi(float cx,float cy){
    drawCar(cx,cy, 0.95f,0.80f,0.05f);
    // Taxi sign on roof (scan-line fill)
    glColor3f(0.10f,0.10f,0.10f);
    glBegin(GL_QUADS);
    glVertex2f(cx+18,cy+36); glVertex2f(cx+37,cy+36);
    glVertex2f(cx+37,cy+42); glVertex2f(cx+18,cy+42);
    glEnd();
    glColor3f(0.95f,0.80f,0.05f);
    glBegin(GL_QUADS);
    glVertex2f(cx+19,cy+37); glVertex2f(cx+36,cy+37);
    glVertex2f(cx+36,cy+41); glVertex2f(cx+19,cy+41);
    glEnd();
    // Rotating beacon — Composite T(roof centre) × R(taxiBeaconAngle) × dot
    float bx=cx+27.5f, by=cy+42;
    glPushMatrix();
    glTranslatef(bx,by,0);
    glRotatef(taxiBeaconAngle,0,0,1);
    glColor3f(1.0f,0.50f,0.10f);
    for(int i=0;i<4;i++){
        float a=i*PI/2.0f;
        drawCircle((int)(cosf(a)*6),(int)(sinf(a)*3),2);
    }
    glPopMatrix();
}

static void drawPowerLines(){
    glColor3f(0.20f,0.20f,0.22f);
    // Lines span between building antenna tops
    float pts[7][2]={
        {105,405},{230,465},{360,515},{500,510},{607,425},{717,390},{800,370}
    };
    for(int i=0;i<6;i++){
        // Catenary sag — Bresenham with midpoint dip
        float x0=pts[i][0],y0=pts[i][1];
        float x1=pts[i+1][0],y1=pts[i+1][1];
        float mx=(x0+x1)*0.5f, my=(y0+y1)*0.5f-12.0f;  // sag
        // Draw as two segments through sag point (simplified catenary)
        csLine(x0,y0,mx,my);
        csLine(mx,my,x1,y1);
    }
}

// ════════════════════════════════════════════════════════════════
//  BLUE TRIANGLE COLLECTIBLE
//  Rides on the 5th car (cars[3]). When that car passes within
//  range of the star the triangle "floats off" the roof, hovers,
//  then the star walks into it and collects it.
//  Once collected the star turns happy and heads back (return walk).
//  Composite T×R×S applied to orbiting triangle.
// ════════════════════════════════════════════════════════════════
static bool  triDropped   = false;  // has it floated off the car?
static bool  triCollected = false;  // has star touched it?
static float triX         = -200.0f;// world x (follows car until dropped)
static float triY         = 195.0f; // world y
static float triOrbitAngle= 0.0f;
static float triPulse     = 1.0f;
static float triAlpha     = 1.0f;



static void drawTriangle(float cx,float cy,float sz,float alpha){
    // Filled equilateral triangle pointing UP (scan-line fill)
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(0.15f,0.55f,1.0f,alpha);
    glBegin(GL_TRIANGLES);
    glVertex2f(cx,       cy+sz);       // top apex
    glVertex2f(cx-sz*0.86f, cy-sz*0.5f); // bottom-left
    glVertex2f(cx+sz*0.86f, cy-sz*0.5f); // bottom-right
    glEnd();
    // Inner lighter core (scan-line fill — layered)
    glColor4f(0.50f,0.80f,1.0f,alpha*0.70f);
    glBegin(GL_TRIANGLES);
    glVertex2f(cx,          cy+sz*0.55f);
    glVertex2f(cx-sz*0.48f, cy-sz*0.28f);
    glVertex2f(cx+sz*0.48f, cy-sz*0.28f);
    glEnd();
    // Outline (Bresenham)
    glColor4f(0.80f,0.92f,1.0f,alpha);
    drawLine((int)cx,         (int)(cy+sz),
             (int)(cx-sz*0.86f),(int)(cy-sz*0.5f));
    drawLine((int)(cx-sz*0.86f),(int)(cy-sz*0.5f),
             (int)(cx+sz*0.86f),(int)(cy-sz*0.5f));
    drawLine((int)(cx+sz*0.86f),(int)(cy-sz*0.5f),
             (int)cx,          (int)(cy+sz));
    // Glow halo (Midpoint Circle — 8-way)
    glColor4f(0.25f,0.65f,1.0f,alpha*0.22f);
    drawCircle((int)cx,(int)cy,(int)(sz*1.3f));
    glDisable(GL_BLEND);
}

static void drawBlueTriangle(float starWX,float starWY){
    if(triCollected){
        // Orbiting the star — composite T×R×S
        float ox=starWX+cosf(triOrbitAngle)*42.0f;
        float oy=starWY+sinf(triOrbitAngle)*24.0f;
        glPushMatrix();
        glTranslatef(ox,oy,0);                         // T
        glRotatef(triOrbitAngle*180.0f/PI,0,0,1);      // R
        glScalef(triPulse,triPulse,1.0f);              // S
        drawTriangle(0,0,10.0f,triAlpha);
        glPopMatrix();
    } else if(triDropped){
        // Floating in air after leaving car — hover bob + arrow hint
        float bob=sinf(gTimer*0.08f)*6.0f;
        float sz=13.0f*triPulse;
        drawTriangle(triX, triY+bob, sz, triAlpha);
        // Upward arrow hint (Bresenham)
        glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
        glColor4f(0.60f,0.85f,1.0f,0.65f*triAlpha);
        drawLine((int)triX,(int)(triY+bob+22),(int)triX,(int)(triY+bob+34));
        drawLine((int)(triX-5),(int)(triY+bob+28),(int)triX,(int)(triY+bob+34));
        drawLine((int)(triX+5),(int)(triY+bob+28),(int)triX,(int)(triY+bob+34));
        glDisable(GL_BLEND);
    }
    // (while on car it is drawn by drawTriangleCar)
}

// TRIANGLE CARRIER CAR — 5th vehicle (purple), carries the blue triangle on its roof
static void drawTriangleCar(float cx,float cy){
    drawCar(cx,cy, 0.45f,0.15f,0.72f);  // purple body
    // Triangle sits on the roof until dropped
    if(!triCollected && !triDropped){
        float bob=sinf(gTimer*0.07f)*3.0f;
        drawTriangle(cx+27.5f, cy+36.0f+bob, 9.0f, 1.0f);
    }
}

static float starX=400,starY=500;
static float starSX=1,starSY=1;
static float starVY=0;
static StarFace starFace;
static float flashAlpha=0;
static bool  ended=false;
static float riseVY=0,riseAcc=0;
static bool  returningHome=false;  // set true after triangle collected

// ════════════════════════════════════════════════════════════════
//  INIT
// ════════════════════════════════════════════════════════════════
void scene4_init(){
    phase=PH_DESCEND; phTimer=0; gTimer=0;
    starX=380; starY=520;
    starSX=1.0f; starSY=1.0f; starVY=0;
    starFace=exprExcited();
    flashAlpha=0; ended=false;
    returningHome=false;
    taxiBeaconAngle=0.0f;

    // Blue triangle — starts on the 5th car (cars[3])
    triDropped=false; triCollected=false;
    triX=-200.0f; triY=210.0f;
    triOrbitAngle=0.0f; triPulse=1.0f; triAlpha=1.0f;

    initBuildings();

    // Only 2 lamp posts remain (right side of scene)
    lamps[0].x=512; lamps[1].x=628;

    // Cars 0-2 normal traffic; car 3 = purple triangle carrier
    cars[0]={-80, 56, 1.8f, 0.65f,0.12f,0.15f};  // red
    cars[1]={ 280, 60, 1.2f, 0.12f,0.22f,0.65f};  // blue
    cars[2]={ 560, 58, 2.2f, 0.20f,0.55f,0.20f};  // green
    cars[3]={-200, 55, 1.5f, 0.45f,0.15f,0.72f};  // purple carrier (starts off-screen left)

}

// ════════════════════════════════════════════════════════════════
//  DISPLAY
// ════════════════════════════════════════════════════════════════
void scene4_display(){
    float t=gTimer*0.016f;

    drawCityBg();

    // Buildings (scan-line fill, windows flood-fill, Bresenham outlines)
    float sway=sinf(t*0.5f)*0.02f;  // very slight
    for(int i=0;i<6;i++) drawBuilding(buildings[i],sway);

    // Building reflections on road (reflection matrix concept)
    drawBuildingReflections();

    // Power lines (Cohen-Sutherland clipped)
    drawPowerLines();

    // Road
    drawRoad();

    // Lamp posts — 2 remaining (Bresenham poles, Midpoint Circle halo, scaling flicker)
    for(int i=0;i<2;i++) drawLamp(lamps[i].x,t);

    // Cars 0-2 normal traffic (translate loop)
    for(int i=0;i<3;i++) drawCar(cars[i].x,cars[i].y,cars[i].r,cars[i].g,cars[i].b);
    // Taxi (composite T×R×S beacon)
    drawTaxi(195,57);
    // Car 3 — purple triangle carrier (5th vehicle)
    drawTriangleCar(cars[3].x,cars[3].y);

    // Blue triangle collectible (dropped/floating or orbiting star)
    drawBlueTriangle(starX,starY);

    // Main star (T + S — no rotation)
    glPushMatrix();
    glTranslatef(starX,starY,0);
    glScalef(starSX,starSY,1.0f);
    drawStarFace(starFace);
    glPopMatrix();

    // (mini-map removed)

    // Flash overlay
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
void scene4_update(int){
    if(ended) return;
    gTimer++; phTimer++;
    float t=gTimer*0.016f;

    auto nextPhase=[&]{ phase=(Phase)((int)phase+1); phTimer=0; };
    auto lerp=[](float a,float b,float s){ return a+(b-a)*s; };

    // Taxi beacon spin (composite T×R×S — every frame)
    taxiBeaconAngle+=4.5f;

    // Cars drive left to right (translation), wrap around
    for(int i=0;i<3;i++){
        cars[i].x+=cars[i].speed;
        if(cars[i].x>870) cars[i].x=-70;
    }

    // ── Car 3 (purple triangle carrier) — translate loop
    cars[3].x += cars[3].speed;
    if(cars[3].x > 870) cars[3].x = -70;

    // ── Triangle logic: rides car → drops near star → collected
    if(!triCollected){
        triPulse = 0.88f+0.12f*sinf(gTimer*0.09f);
        if(!triDropped){
            // Triangle position tracks the car's roof
            triX = cars[3].x + 27.5f;
            triY = cars[3].y  + 39.0f;
            // Drop when the car is within 90px of the star horizontally
            float dx = triX - starX;
            if(fabsf(dx) < 90.0f && cars[3].x > 50.0f){
                triDropped = true;
                // Triangle stays at current world position and hovers
            }
        } else {
            // Slowly float up toward star height while waiting
            triY = lerp(triY, starY + 5.0f, 0.025f);
            // Collect when star touches it
            float dx=starX-triX, dy=starY-triY;
            if(dx*dx+dy*dy < 42.0f*42.0f){
                triCollected      = true;
                triAlpha          = 1.0f;
                returningHome     = true;
                starFace          = exprHappy();
            }
        }
    } else {
        // Orbiting the star
        triOrbitAngle += 0.038f;
        triPulse = 0.82f+0.18f*sinf(gTimer*0.11f);
        if(phase==PH_LAUNCH) triAlpha = lerp(triAlpha, 0.0f, 0.014f);
    }

    // ── PH_DESCEND (0–400) ────────────────────────────────────
    // Star falls from sky, lands on road with squash & stretch
    if(phase==PH_DESCEND){
        if(phTimer<120){
            starVY-=1.6f;
            starY+=starVY*0.016f*50.0f;
            starSX=lerp(starSX,1.0f,0.04f);
            starSY=lerp(starSY,1.0f,0.04f);
            if(starY<=168.0f){
                starY=168.0f; starVY=0;
                starSX=2.0f; starSY=0.30f;  // squash on land
            }
        } else if(phTimer<180){
            // Stretch up — follow-through
            starSX=lerp(starSX,0.75f,0.10f);
            starSY=lerp(starSY,1.40f,0.10f);
            starY=lerp(starY,188.0f,0.10f);
        } else if(phTimer<260){
            starSX=lerp(starSX,1.0f,0.08f);
            starSY=lerp(starSY,1.0f,0.08f);
            starY=lerp(starY,168.0f,0.08f);
        } else {
            // Settle — look around excitedly
            float bob=sinf((phTimer-260)*0.12f)*12.0f;
            starY=168.0f+fabsf(bob)*0.5f;
            starSX=1.0f+fabsf(bob)*0.004f;
            starSY=1.0f-fabsf(bob)*0.006f;
        }
        starFace=exprExcited();
        if(phTimer>400) nextPhase();
    }

    // ── PH_EXPLORE (400–1400) ─────────────────────────────────
    // Star slides right along road, amazed by the city.
    // If triangle collected mid-phase, star happily turns back left.
    else if(phase==PH_EXPLORE){
        if(!returningHome){
            starX += 1.4f;
            if(starX > 580.0f) starX = 580.0f;
        } else {
            // Happily walking back left after collecting triangle
            starX -= 1.0f;
            if(starX < 50.0f) starX = 50.0f;
        }
        starY = lerp(starY, 168.0f, 0.06f);

        float bob = sinf(t*5.5f)*0.025f;
        starSX = 1.0f-bob; starSY = 1.0f+bob;

        if(returningHome){
            starFace = exprHappy();
        } else if(phTimer<300)  starFace = exprExcited();
        else if(phTimer<600)    starFace = exprHappy();
        else                    starFace = exprExcited();

        if(phTimer > 1000) nextPhase();
    }

    // ── PH_LAUNCH (2800–3600) ─────────────────────────────────
    // Anticipation squash → rocket upward → flash → scene 5
    else if(phase==PH_LAUNCH){
        if(phTimer==1){
            starSX=1.8f; starSY=0.30f;  // deep anticipation squash
            riseVY=0; riseAcc=0;
            starFace=exprDetermined();
        }
        if(phTimer<20){
            // Hold squash
        } else {
            riseAcc+=0.14f;
            riseVY+=riseAcc*0.06f;
            starY+=riseVY;

            // Squash & stretch — elongate with speed
            starSY=1.0f+riseVY*0.028f;
            starSX=1.0f/starSY;
            if(starSX<0.25f) starSX=0.25f;

            starFace=(phTimer>30)?exprExcited():exprDetermined();
        }

        if((starY>590.0f||phTimer>700) && flashAlpha<0.01f)
            flashAlpha=0.01f;
        if(flashAlpha>=0.01f){
            flashAlpha+=0.040f;
            if(flashAlpha>=1.0f && !ended){
                ended=true;
                triggerSceneEnd();
            }
        }
    }
}