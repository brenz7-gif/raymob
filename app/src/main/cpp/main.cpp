#include "raylib.h"
#include <algorithm>
#include <cmath>
#include <vector>

static constexpr float PI = 3.14159265f;
struct Shot { Vector2 p,v; float r,damage,life; bool friendly; Color color; };
struct Hero { const char* name; Color color; float hp,speed,damage,rate,cooldown; };
static const Hero heroes[] = {
    {"IRON AVENGER", RED, 110, 250, 22, .25f, 4.0f},
    {"THUNDER GOD", GOLD, 125, 225, 28, .42f, 5.0f},
    {"STAR GUARDIAN", BLUE, 145, 235, 18, .34f, 3.5f}
};
static float len(Vector2 v){return std::sqrt(v.x*v.x+v.y*v.y);}
static Vector2 norm(Vector2 v){float l=len(v); return l>.001f?Vector2{v.x/l,v.y/l}:Vector2{1,0};}
static Vector2 add(Vector2 a,Vector2 b){return {a.x+b.x,a.y+b.y};}
static Vector2 mul(Vector2 a,float s){return {a.x*s,a.y*s};}
static float dist(Vector2 a,Vector2 b){return len({a.x-b.x,a.y-b.y});}
static float clampf(float v,float lo,float hi){return std::max(lo,std::min(hi,v));}

struct Game {
    int state=0, hero=0, w=960,h=540;
    Vector2 player{150,270}, boss{760,270}, shield{0,0}, shieldV{0,0};
    float hp=110,bhp=420,attack=0,power=0,invuln=0,bossShot=1,shock=0,moveClock=0,flash=0;
    bool shieldBack=false;
    std::vector<Shot> shots;
};
static void reset(Game&g){
    g.state=1; g.player={g.w*.18f,g.h*.5f}; g.boss={g.w*.79f,g.h*.5f};
    g.hp=heroes[g.hero].hp; g.bhp=420; g.attack=g.power=g.invuln=g.shock=g.moveClock=g.flash=0;
    g.bossShot=1; g.shots.clear(); g.shield={0,0}; g.shieldBack=false;
}
static void shot(Game&g,Vector2 p,Vector2 v,float r,float d,bool friendly,Color c){
    g.shots.push_back({p,v,r,d,3,friendly,c});
}
static bool circleButton(Vector2 p,float x,float y,float r){return dist(p,{x,y})<=r;}
static void bar(int x,int y,int w,float v,float max,Color c,const char*label){
    DrawText(label,x,y-19,14,RAYWHITE); DrawRectangle(x,y,w,13,Color{40,45,60,255});
    DrawRectangle(x,y,(int)(w*clampf(v/max,0,1)),13,c); DrawRectangleLines(x,y,w,13,LIGHTGRAY);
}
int main(){
    SetConfigFlags(FLAG_FULLSCREEN_MODE | FLAG_MSAA_4X_HINT);
    InitWindow(0,0,"DOOMSDAY: MOBILE");
    SetTargetFPS(60);
    Game g; g.w=GetScreenWidth(); g.h=GetScreenHeight();
    if(g.w<g.h){ std::swap(g.w,g.h); }
    // All gameplay coordinates are in a 960x540 virtual landscape.
    const float VW=960, VH=540;
    auto toVirtual=[&](Vector2 p){return Vector2{p.x*VW/GetScreenWidth(),p.y*VH/GetScreenHeight()};};
    auto drawText=[&](const char*t,int x,int y,int size,Color c){DrawText(t,x,y,size,c);};
    while(!WindowShouldClose()){
        float dt=std::min(GetFrameTime(),.033f);
        Vector2 touch=GetMousePosition();
        if(GetTouchPointCount()>0) touch=GetTouchPosition(0);
        Vector2 pointer=toVirtual(touch);
        bool pressed=IsMouseButtonPressed(MOUSE_BUTTON_LEFT) || (GetTouchPointCount()>0 && GetTouchPointId(0)>=0);
        bool held=IsMouseButtonDown(MOUSE_BUTTON_LEFT) || GetTouchPointCount()>0;
        // Virtual landscape canvas scaled to the actual device display.
        BeginDrawing(); ClearBackground(Color{12,16,29,255});
        float sx=(float)GetScreenWidth()/VW, sy=(float)GetScreenHeight()/VH;
        EndDrawing();
        // Draw gameplay in a fixed virtual canvas, then scale it to any phone aspect.
        RenderTexture2D target=LoadRenderTexture((int)VW,(int)VH);
        BeginTextureMode(target);
        ClearBackground(Color{12,16,29,255});
        for(int x=0;x<960;x+=48) DrawLine(x,0,x,540,Color{27,35,53,255});
        for(int y=0;y<540;y+=48) DrawLine(0,y,960,y,Color{27,35,53,255});
        DrawRectangleLines(25,55,910,460,Color{75,88,115,255});
        DrawCircleLines(480,270,145,Color{35,48,70,255});

        if(g.state==0){
            DrawText("DOOMSDAY: LAST STAND",205,72,38,RAYWHITE);
            DrawText("Choose your hero",385,145,22,LIGHTGRAY);
            const char* names[]={"1  IRON AVENGER","2  THUNDER GOD","3  STAR GUARDIAN"};
            for(int i=0;i<3;i++){
                Rectangle r{95.0f+i*260,205,245,95};
                DrawRectangleRounded(r,.12f,i==g.hero?Color{70,85,120,255}:Color{32,40,59,255});
                DrawRectangleLinesEx(r, i==g.hero?3:1, i==g.hero?GOLD:GRAY);
                DrawText(names[i],r.x+16,r.y+34,17,RAYWHITE);
            }
            DrawText("TAP A HERO, THEN TAP START",320,350,20,GOLD);
            DrawRectangleRounded({365,400,230,65},.2f,Color{65,105,170,255});
            DrawText("START BATTLE",397,421,21,RAYWHITE);
            if(pressed){
                if(pointer.y>195&&pointer.y<310){
                    int idx=(int)((pointer.x-95)/260);
                    if(idx>=0&&idx<3)g.hero=idx;
                }
                if(pointer.x>350&&pointer.x<610&&pointer.y>390&&pointer.y<480)reset(g);
            }
        } else {
            const Hero&h=heroes[g.hero];
            g.attack=std::max(0.0f,g.attack-dt); g.power=std::max(0.0f,g.power-dt);
            g.invuln=std::max(0.0f,g.invuln-dt); g.flash=std::max(0.0f,g.flash-dt);
            // Left virtual joystick: hold anywhere in lower-left quadrant.
            Vector2 move{0,0};
            if(held && pointer.x<390 && pointer.y>250){
                Vector2 center{145,405}; move=norm({pointer.x-center.x,pointer.y-center.y});
                if(dist(pointer,center)<24)move={0,0};
            }
            g.player=add(g.player,mul(move,h.speed*dt));
            g.player.x=clampf(g.player.x,45,915); g.player.y=clampf(g.player.y,75,490);
            // Aim at the boss; dedicated touch buttons keep controls simple on phones.
            Vector2 aim=norm({g.boss.x-g.player.x,g.boss.y-g.player.y});
            bool attackTap=pressed&&circleButton(pointer,790,420,53);
            bool powerTap=pressed&&circleButton(pointer,900,420,53);
            bool dashTap=pressed&&circleButton(pointer,680,420,43);
            if(dashTap){g.player=add(g.player,mul(aim,90));g.invuln=.45f;}
            if((attackTap || IsKeyPressed(KEY_SPACE))&&g.attack<=0){
                g.attack=h.rate;
                if(g.hero==2){if(g.shield.x==0){g.shield=g.player;g.shieldV=mul(aim,560);g.shieldBack=false;}}
                else shot(g,add(g.player,mul(aim,22)),mul(aim,620),8,h.damage,true,h.color);
            }
            if(powerTap&&g.power<=0){
                g.power=h.cooldown;
                if(g.hero==0)shot(g,add(g.player,mul(aim,22)),mul(aim,850),16,75,true,SKYBLUE);
                if(g.hero==1){if(dist(g.player,g.boss)<260)g.bhp-=95;}
                if(g.hero==2){g.hp=std::min(h.hp,g.hp+28);g.invuln=.7f;}
            }
            g.bossShot-=dt;
            if(g.bossShot<=0){
                g.bossShot=1.35f; Vector2 d=norm({g.player.x-g.boss.x,g.player.y-g.boss.y});
                shot(g,add(g.boss,mul(d,42)),mul(d,250),10,15,false,Color{205,95,255,255});
                shot(g,add(g.boss,mul(d,42)),mul(Vector2{-d.y,d.x},170),8,9,false,Color{170,105,230,255});
            }
            g.moveClock+=dt;
            if(g.moveClock>4.5f&&g.shock<=0){g.shock=1.0f;g.moveClock=0;}
            if(g.shock>0){g.shock-=dt;if(g.shock<=0&&dist(g.player,g.boss)<145&&g.invuln<=0){g.hp-=28;g.invuln=.7f;}}
            Vector2 toward=norm({760-g.boss.x,g.player.y-g.boss.y});
            g.boss=add(g.boss,mul(toward,35*dt));g.boss.x=clampf(g.boss.x,590,870);g.boss.y=clampf(g.boss.y,105,440);
            if(g.hero==2&&g.shield.x!=0){
                g.shield=add(g.shield,mul(g.shieldV,dt));
                if(!g.shieldBack&&dist(g.shield,g.boss)<50){g.bhp-=38;g.shieldBack=true;}
                if(g.shieldBack){g.shieldV=mul(norm({g.player.x-g.shield.x,g.player.y-g.shield.y}),650);if(dist(g.shield,g.player)<24)g.shield={0,0};}
                else if(g.shield.x<0||g.shield.x>960||g.shield.y<0||g.shield.y>540)g.shieldBack=true;
            }
            for(auto&s:g.shots){
                s.p=add(s.p,mul(s.v,dt));s.life-=dt;
                if(s.friendly&&dist(s.p,g.boss)<48+s.r){g.bhp-=s.damage;s.life=0;}
                if(!s.friendly&&dist(s.p,g.player)<23+s.r&&g.invuln<=0){g.hp-=s.damage;g.invuln=.55f;s.life=0;}
            }
            g.shots.erase(std::remove_if(g.shots.begin(),g.shots.end(),[](const Shot&s){return s.life<=0;}),g.shots.end());
            if(g.bhp<=0)g.state=2;if(g.hp<=0)g.state=3;

            if(g.shock>0){DrawCircleLines((int)g.boss.x,(int)g.boss.y,145,RED);DrawText("DANGER!",(int)g.boss.x-38,(int)g.boss.y-75,17,RED);}
            DrawCircleV(g.boss,42,Color{85,45,115,255});DrawCircleLines((int)g.boss.x,(int)g.boss.y,42,VIOLET);
            DrawCircleV(add(g.boss,{-13,-7}),6,RED);DrawCircleV(add(g.boss,{13,-7}),6,RED);
            DrawCircleV(g.player,19,g.invuln>0?WHITE:h.color);DrawCircleLines((int)g.player.x,(int)g.player.y,20,RAYWHITE);
            for(const auto&s:g.shots)DrawCircleV(s.p,s.r,s.color);
            if(g.shield.x!=0)DrawCircleV(g.shield,13,SKYBLUE);
            bar(22,25,300,g.hp,h.hp,GREEN,"HERO");bar(638,25,300,g.bhp,420,RED,"DOOMBRINGER");
            // On-screen joystick and action buttons.
            DrawCircleLines(145,405,64,Color{170,190,220,150});DrawCircleV(add({145,405},mul(move,35)),24,Color{120,145,185,170});
            DrawCircleV({680,420},39,Color{80,105,145,210});DrawCircleLines(680,420,39,RAYWHITE);DrawText("DASH",650,414,15,RAYWHITE);
            DrawCircleV({790,420},48,Color{55,115,190,230});DrawCircleLines(790,420,48,RAYWHITE);DrawText("HIT",772,414,18,RAYWHITE);
            DrawCircleV({900,420},48,Color{135,80,175,230});DrawCircleLines(900,420,48,RAYWHITE);DrawText("POWER",866,414,15,RAYWHITE);
            DrawText(g.power<=0?"POWER READY":TextFormat("POWER %.1f",g.power),22,510,15,GOLD);
        }
        if(g.state==2||g.state==3){
            DrawRectangle(0,0,960,540,Color{4,7,15,210});
            DrawText(g.state==2?"VICTORY!":"GAME OVER",345,190,52,g.state==2?GOLD:RED);
            DrawText(g.state==2?"The world survives!":"The Doombringer won this battle.",300,265,21,RAYWHITE);
            DrawRectangleRounded({350,335,260,70},.2f,Color{65,105,170,255});
            DrawText("TAP TO RESTART",385,359,20,RAYWHITE);
            if(pressed&&pointer.x>330&&pointer.x<630&&pointer.y>320&&pointer.y<430)reset(g);
        }
        EndTextureMode();
        BeginDrawing();
        ClearBackground(BLACK);
        DrawTexturePro(target,{0,0,(float)target.texture.width,-(float)target.texture.height},
                       {0,0,(float)GetScreenWidth(),(float)GetScreenHeight()},{0,0},0,WHITE);
        EndDrawing();
        UnloadRenderTexture(target);
    }
    CloseWindow();return 0;
}
