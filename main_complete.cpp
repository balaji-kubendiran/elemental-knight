// ============================================================
//  Deadline — Forest Arena
//  Characters: Ice, Water, NightBorne
//  P1=Keyboard (configurable), P2=Mouse (with joystick alt)
//  P3=Numpad (with joystick alt)
// ============================================================
#include "raylib.h"
#include <cstdio>
#include <cmath>
#include <cstring>
#include <direct.h>   // _mkdir on Windows/MinGW

static Sound sndMelee,sndRanged,sndDash,sndDemonHit;
// Voice packs for NightBorne enemies
static Sound sndKinichAtk[2],sndKinichHit[2];
// Voice packs for female characters (Lyra, Water)
static Sound sndKachinaAtk[2],sndKachinaHit[2];
// Legacy sounds for compatibility
static Sound sndKAtk,sndKHeavy,sndMAtk,sndMHit;
static Music openingMusic,nextLevelMusic,witchFinalTalk,witchDeathTalk;
static float musicVol=1.0f; static bool musicFadingOut=false;
static const float FADE_DUR=1.5f; static float fadeTimer=0.0f;

template<typename T> T clamp(T v,T lo,T hi){return v<lo?lo:(v>hi?hi:v);}

enum AppState{MENU_MAIN,MENU_NEWGAME,MENU_CHARSELECT,MENU_OPTIONS,MENU_INPUT_SELECT,MENU_MULTIPLAYER,MENU_MORE_LEVELS,CUTSCENE_INTRO,GAME_PLAYING,GAME_OVER,GAME_PAUSED,LEVEL_COMPLETE,CUTSCENE_MONUMENT,CUTSCENE_FINAL_VICTORY,GAME_WIN};
static AppState appState=MENU_MAIN;
static int currentLevel=1;
static int numPlayers=1;
static int charSelectPhase=0;   // which player is currently picking
static bool moreLevelsMode=false;  // true if player selected "More Levels", false for main campaign
static float pauseToggleCooldown=0.0f;   // Cooldown to prevent rapid pause toggle

// ── DEBUG: Nightborne Idle Flicker Detection ──────────────────
static bool debugNBIdle=false;  // Toggle with 'D' key
static bool debugAnimDetail=false;  // Toggle with 'G' key - detailed frame/timer logging
static int lastLoggedFrame=-999;  // Prevent log spam

// ── Frame Debug Mode (set from Options) ───────────────────────
static bool frameDebugMode=false;
static const float FRAME_DEBUG_SLOW=0.12f; // dt multiplier in frame debug mode
// Per-player flicker tracking (prev anim & frame for detecting unexpected resets)
static int dbgPrevAnim[3]={-1,-1,-1};
static int dbgPrevFrame[3]={0,0,0};
static bool dbgFlicker[3]={false,false,false};

// ── Cutscene (Eleonore intro) ──────────────────────────────
static const int EL_IDLE_F=9;
static Texture2D elIdle[EL_IDLE_F];
static Texture2D elShadow[EL_IDLE_F];
static Texture2D joystickTex;
static Music witchTalk;
static bool witchTalkActive=false;
static int   csElFrame=0;
static float csElTimer=0;
static float csElBobTime=0;
static int   csDialogLine=0;
static int   csDialogChar=0;
static float csTypingTimer=0;
static const char* csLines[]={
    "Look at you... the 'Elemental Knight.' Is this all the resistance your kingdom could muster?",
    "Pathetic. I didn't just break the seal; I unraveled it.",
    "This is your demise, little spark. I am going to destroy your kingdom, and I will start by snuffing you out.",
    "Don't die too quickly. I want you to watch as the Void consumes everything you love!"
};
static const int CS_LINE_COUNT=4;
static float csLineDurations[CS_LINE_COUNT]={5.0f,3.5f,7.0f,5.5f}; // seconds per line (overridden at runtime)
static float csLineTimer=0;

// ── Cutscene Level 3 Intro (Eleonore intro to obelisk) ────────
static int csL3ElFrame=0;
static float csL3ElTimer=0,csL3ElBobTime=0;
static int csL3DialogLine=0,csL3DialogChar=0;
static float csL3TypingTimer=0,csL3LineTimer=0;
static Texture2D stoneIdleFrame;  // Flying stone idle
static const char* csL3Lines[]={
    "You think you've won? You think this world falls just because you've struck me?",
    "Look behind you, fool. As long as my Obelisk stands, the fire will never fade,",
    "and your darkness has no home here.",
    "You cannot destroy what is eternally fueled."
};
static const int CS_L3_LINE_COUNT=4;
static float csL3LineDurations[CS_L3_LINE_COUNT]={4.5f,5.0f,3.0f,4.5f};

// ── Cutscene Victory (Eleonore death) ──────────────────────────
static int csVicElFrame=0;
static float csVicElTimer=0,csVicElBobTime=0;
static int csVicDialogLine=0,csVicDialogChar=0;
static float csVicTypingTimer=0,csVicLineTimer=0;
static float vicFadeTimer=0;  // For fade in/out
static const char* csVicLines[]={
    "The fire... it's gone. You've won, Elemental Knight.",
    "Perhaps my flame burned too bright to see the truth.",
    "I thought I was the sun, but I was only a wildfire.",
    "It seems I was... wrong in my way."
};
static const int CS_VIC_LINE_COUNT=4;
static float csVicLineDurations[CS_VIC_LINE_COUNT]={3.5f,4.0f,3.5f,4.0f};

// ── Level Complete state ───────────────────────────────────
static float levelCompleteTimer=0.0f;
static const float LC_FADE_DUR=1.0f;

// ── Water Heal state ────────────────────────────────────────────
static bool healActive=false;
static float healTimer=0.0f;
static int healingPlayerIdx=-1;
static const float HEAL_ANIM_DURATION=0.8f;  // Animation duration for bar fill
static const int HEAL_TARGET_HP=90;  // Heal to 90% HP

// ── Simplified to 2 levels only ────────────────────────────────

// ── Options / Pause state ──────────────────────────────────────
static AppState optionsPrevState=MENU_MAIN; // where to return after Options
// ── Save/Load ─────────────────────────────────────────────
struct SaveData{
    int numPlayers; float camX;
    int pCharType[3],pHp[3]; float pX[3];
    int dHp[3],dStateInt[3]; float dX[3];
    int nbeHp[2],nbeDead[2]; float nbeX[2];
};
static bool WriteSave(const SaveData& s){
    _mkdir("savedfiles");
    FILE* f=fopen("savedfiles/save.dat","w");
    if(!f) return false;
    fprintf(f,"DEADLINE_SAVE_V1\n%d %f\n",s.numPlayers,s.camX);
    for(int i=0;i<s.numPlayers;i++) fprintf(f,"%d %d %f\n",s.pCharType[i],s.pHp[i],s.pX[i]);
    for(int i=0;i<3;i++) fprintf(f,"%d %d %f\n",s.dHp[i],s.dStateInt[i],s.dX[i]);
    for(int i=0;i<2;i++) fprintf(f,"%d %d %f\n",s.nbeHp[i],s.nbeDead[i],s.nbeX[i]);
    fclose(f); return true;
}
static bool ReadSave(SaveData& s){
    FILE* f=fopen("savedfiles/save.dat","r");
    if(!f) return false;
    char hdr[32]; fscanf(f,"%31s",hdr);
    if(fscanf(f,"%d %f",&s.numPlayers,&s.camX)!=2){fclose(f);return false;}
    for(int i=0;i<s.numPlayers;i++) fscanf(f,"%d %d %f",&s.pCharType[i],&s.pHp[i],&s.pX[i]);
    for(int i=0;i<3;i++) fscanf(f,"%d %d %f",&s.dHp[i],&s.dStateInt[i],&s.dX[i]);
    for(int i=0;i<2;i++) fscanf(f,"%d %d %f",&s.nbeHp[i],&s.nbeDead[i],&s.nbeX[i]);
    fclose(f); return true;
}
static bool HasSave(){ FILE* f=fopen("savedfiles/save.dat","r"); if(f){fclose(f);return true;}return false; }

enum CharType{CHAR_ICE,CHAR_WATER,CHAR_NIGHTBORNE};

// Helper function to play random voice sounds based on character type
// attackType: 0=attack, 1=damage/hit
inline void PlayCharacterVoice(CharType charType, int attackType){
    if(attackType==0){ // Attack sounds
        if(charType==CHAR_NIGHTBORNE){
            PlaySound(sndKinichAtk[GetRandomValue(0,1)]);
        } else { // CHAR_ICE (Lyra) or CHAR_WATER
            PlaySound(sndKachinaAtk[GetRandomValue(0,1)]);
        }
    } else { // Damage/hit sounds
        if(charType==CHAR_NIGHTBORNE){
            PlaySound(sndKinichHit[GetRandomValue(0,1)]);
        } else { // CHAR_ICE (Lyra) or CHAR_WATER
            PlaySound(sndKachinaHit[GetRandomValue(0,1)]);
        }
    }
}

static const int   SW=1920,SH=1080,WORLD_W=2700;
static const float GROUND_Y=780,GRAVITY=900,JUMP_VEL=-520;

// ── Texture helpers ───────────────────────────────────────────
static Texture2D LoadStripMagenta(const char* path){
    Image img=LoadImage(path); ImageFormat(&img,PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    unsigned char* p=(unsigned char*)img.data; int n=img.width*img.height;
    // Remove magenta: R high, G low, B high (any intensity)
    for(int i=0;i<n;i++){
        unsigned char r=p[i*4], g=p[i*4+1], b=p[i*4+2];
        if(r>100 && g<130 && b>100 && (r+b)>(g*2)) p[i*4+3]=0;  // magenta detection
    }
    Texture2D t=LoadTextureFromImage(img); UnloadImage(img); SetTextureFilter(t,TEXTURE_FILTER_POINT); return t;
}
static Texture2D LoadBlackBG(const char* path){
    Image img=LoadImage(path); ImageFormat(&img,PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    unsigned char* p=(unsigned char*)img.data; int n=img.width*img.height;
    for(int i=0;i<n;i++) if(p[i*4]<25&&p[i*4+1]<25&&p[i*4+2]<25) p[i*4+3]=0;
    Texture2D t=LoadTextureFromImage(img); UnloadImage(img); SetTextureFilter(t,TEXTURE_FILTER_POINT); return t;
}
static Texture2D LoadStripCyan(const char* path){
    Image img=LoadImage(path); ImageFormat(&img,PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    unsigned char* p=(unsigned char*)img.data; int n=img.width*img.height;
    for(int i=0;i<n;i++) if(p[i*4]<100&&p[i*4+1]>150&&p[i*4+2]>180) p[i*4+3]=0;
    Texture2D t=LoadTextureFromImage(img); UnloadImage(img); SetTextureFilter(t,TEXTURE_FILTER_POINT); return t;
}
static void LoadSeq(Texture2D* arr,int n,const char* fmt){
    for(int i=0;i<n;i++){char buf[512];snprintf(buf,512,fmt,i+1);arr[i]=LoadTexture(buf);SetTextureFilter(arr[i],TEXTURE_FILTER_POINT);}
}
static void FreeSeq(Texture2D* arr,int n){for(int i=0;i<n;i++) UnloadTexture(arr[i]);}

static const char* KeyStr(int k){
    static char buf[16];
    if(k>=65&&k<=90){buf[0]=(char)k;buf[1]=0;return buf;}
    switch(k){
    case 32:  return "SPACE";  case 256: return "ESC";    case 257: return "ENTER";
    case 258: return "TAB";    case 259: return "BKSP";   case 261: return "DEL";
    case 262: return "RIGHT";  case 263: return "LEFT";   case 264: return "DOWN";
    case 265: return "UP";     case 280: return "CAPS";   case 340: return "LSHFT";
    case 341: return "LCTRL";  case 342: return "LALT";   case 344: return "RSHFT";
    case 345: return "RCTRL";  case 346: return "RALT";
    case 48:  return "0";  case 49: return "1"; case 50: return "2";
    case 51:  return "3";  case 52: return "4"; case 53: return "5";
    case 54:  return "6";  case 55: return "7"; case 56: return "8"; case 57: return "9";
    }
    if(k>=320&&k<=329){snprintf(buf,16,"NP%d",k-320);return buf;}
    if(k==330) return "NP."; if(k==331) return "NP/"; if(k==332) return "NP*";
    if(k==333) return "NP-"; if(k==334) return "NP+"; if(k==335) return "NPENTR";
    snprintf(buf,16,"[%d]",k); return buf;
}

// ── Key config ────────────────────────────────────────────────
// 11 actions: 0=moveL 1=moveR 2=jump 3=melee 4=ranged 5=dash 6=sk1 7=sk2 8=sk3 9=aoe 10=back
static const char* keyLabels[11]={"Move L","Move R","Jump","Melee","Ranged","Dash","Skill1","Skill2","Skill3","AOE","Back"};
static const char* gpLabels[9]={"Move","Jump","Melee/ATK1","Ranged/ATK2","Dash/SURF","ATK3","AirAttack","Heal","Special"};
struct KeyConfig{
    int keys[11];
    KeyConfig(){keys[0]=KEY_A;keys[1]=KEY_D;keys[2]=KEY_W;keys[3]=KEY_J;keys[4]=KEY_K;
                keys[5]=KEY_L;keys[6]=KEY_U;keys[7]=KEY_I;keys[8]=KEY_O;keys[9]=KEY_P;keys[10]=KEY_BACKSPACE;}
};
// P2 default: arrow keys + numpad attacks
struct P2KeyConfig{
    int keys[11];
    P2KeyConfig(){keys[0]=KEY_LEFT;keys[1]=KEY_RIGHT;keys[2]=KEY_UP;keys[3]=KEY_KP_1;keys[4]=KEY_KP_2;
                  keys[5]=KEY_KP_3;keys[6]=KEY_KP_4;keys[7]=KEY_KP_5;keys[8]=KEY_KP_6;keys[9]=KEY_KP_0;keys[10]=KEY_BACKSPACE;}
};
struct GamepadConfig{
    int buttons[9];
    GamepadConfig(){buttons[0]=GAMEPAD_BUTTON_LEFT_FACE_LEFT;buttons[1]=GAMEPAD_BUTTON_RIGHT_FACE_DOWN;
                    buttons[2]=GAMEPAD_BUTTON_RIGHT_FACE_LEFT;buttons[3]=GAMEPAD_BUTTON_RIGHT_FACE_RIGHT;
                    buttons[4]=GAMEPAD_BUTTON_RIGHT_FACE_UP;buttons[5]=GAMEPAD_BUTTON_RIGHT_TRIGGER_1;
                    buttons[6]=GAMEPAD_BUTTON_LEFT_TRIGGER_2;buttons[7]=GAMEPAD_BUTTON_LEFT_TRIGGER_1;
                    buttons[8]=GAMEPAD_BUTTON_RIGHT_TRIGGER_2;}
};
static KeyConfig p1Keys;
static P2KeyConfig p2Keys;
static GamepadConfig p1Gamepad;
static GamepadConfig p2Gamepad;
static int rebindTarget=-1;    // P1 key rebind (-1=none, 0-10=index)
static int rebindTargetP2=-1;  // P2 key rebind
static int gpRebindTarget=-1;
static int controlMethod=0;
static int p1InputMethod=0;    // 0=keyboard, 1=gamepad
static int menuInputSel=0;
static int menuCurSel=0;
static int charSelectCursor=0; // gamepad cursor for char select (0-3)
static int optionsTab=0;       // 0=P1 Keys  1=P2 Keys  2=Gamepad
static bool mpInputFlow=false;

// ── Clip ──────────────────────────────────────────────────────
struct Clip{
    int frame=0,maxF=1; float spd=0.1f,timer=0; bool loop=true,done=false;
    void set(int f,float s,bool lp){frame=0;maxF=f;spd=s;loop=lp;timer=0;done=false;}
    void tick(float dt){
        done=false;timer+=dt;if(timer<spd) return;
        // Handle timer wraparound carefully - limit frame advance per tick
        int advanceFrames=0;
        while(timer>=spd){timer-=spd;advanceFrames++;}
        // Only advance accumulated frames, max 2 per tick to prevent skipping
        advanceFrames=advanceFrames>2?2:advanceFrames;
        for(int i=0;i<advanceFrames;i++){
            if(++frame>=maxF){if(loop) frame=0;else{frame=maxF-1;done=true;break;}}
        }
    }
};

// ── Unified character height — all characters render at this height ──
static const float NORM_CHAR_H=280.0f;

// ── Ice (Lyra) sheet ──────────────────────────────────────────
static const int LFW=328,LFH=326; static const float LSC=(NORM_CHAR_H*1.2f)/(float)LFH;
static const int ROW_IDLE=0,ROW_RUN=1,ROW_DASH=2,ROW_RANGED=3,ROW_MELEE=4;
static const int FRM_IDLE=5,FRM_RUN=8,FRM_DASH=5,FRM_RANGED=8,FRM_MELEE=8;
enum LyraAnim{LA_IDLE,LA_RUN,LA_DASH,LA_RANGED,LA_MELEE};

// ── Water sheet 9216x1920, 288x128 per frame, 32 cols x 15 rows ──
//  Row 0: idle(8f)    Row 1: walk(10f)   Row 2: surf(8f)
//  Row 3: jump_up(3f) Row 4: jump_dn(3f) Row 5: air_atk(8f)
//  Row 6: tumble(6f)  Row 7: 1_atk(7f)   Row 8: 2_atk(21f)
//  Row 9: 3_atk(27f)  Row10: sp_atk(32f) Row11: heal(12f)
//  Row12: defend(12f) Row13: take_hit(7f) Row14: death(16f)
static const int WFW=288,WFH=128; static const float WSC=(NORM_CHAR_H*1.8f)/(float)WFH;
enum WaterAnim{
    WA_IDLE=0, WA_WALK, WA_SURF, WA_JUMP_UP, WA_JUMP_DOWN,
    WA_AIR_ATK, WA_TUMBLE, WA_ATK1, WA_ATK2, WA_ATK3,
    WA_SP_ATK, WA_HEAL, WA_DEFEND, WA_TAKE_HIT, WA_DEATH
};
struct WaterAnimDef{int row,frames;float spd;bool loop,attack;};
static const WaterAnimDef WA[]={
    { 0,  8,0.14f,true, false}, // WA_IDLE
    { 1, 10,0.09f,true, false}, // WA_WALK
    { 2,  8,0.07f,false,false}, // WA_SURF (dash)
    { 3,  3,0.10f,false,false}, // WA_JUMP_UP
    { 4,  3,0.12f,false,false}, // WA_JUMP_DOWN
    { 5,  8,0.08f,false,true }, // WA_AIR_ATK
    { 6,  6,0.08f,false,false}, // WA_TUMBLE
    { 7,  7,0.08f,false,true }, // WA_ATK1
    { 8, 21,0.06f,false,true }, // WA_ATK2
    { 9, 27,0.06f,false,true }, // WA_ATK3
    {10, 32,0.05f,false,true }, // WA_SP_ATK
    {11, 12,0.08f,false,false}, // WA_HEAL
    {12, 12,0.08f,false,false}, // WA_DEFEND
    {13,  7,0.08f,false,false}, // WA_TAKE_HIT
    {14, 16,0.07f,false,false}, // WA_DEATH
};

// ── NightBorne sheet: 5 rows x 23 cols, 80x80 per frame ─────────
//  Row 0: Idle(9f)   Row 1: Run(6f)    Row 2: Attack(12f)
//  Row 3: Hurt(5f)   Row 4: Death(23f)
static const int NBFW=80,NBFH=80; static const float NBSC=(NORM_CHAR_H*1.8f)/(float)NBFH;

enum NBanim{NB_IDLE=0,NB_RUN,NB_ATTACK,NB_HURT,NB_DEATH};
struct NBAnimDef{int row,col,frames;float spd;bool loop,attack;};
static const NBAnimDef NBA[]={
    {0, 0, 9,0.12f,true, false}, // NB_IDLE   — row 0, 9 frames   [ORIGINAL: 0.12f]
    {1, 0, 6,0.09f,true, false}, // NB_RUN    — row 1, 6 frames
    {2, 0,12,0.07f,false,true }, // NB_ATTACK — row 2, 12 frames
    {3, 0, 5,0.08f,false,false}, // NB_HURT   — row 3, 5 frames
    {4, 0,23,0.06f,false,false}, // NB_DEATH  — row 4, 23 frames
};
// Debug speeds for slow-motion analysis
static const float NB_IDLE_SLOW=0.40f;  // Slowed down for flicker detection


// ── HitRect ───────────────────────────────────────────────────
struct HitRect{float x,y,w,h;};
static bool HROverlap(HitRect a,HitRect b){return a.x<b.x+b.w&&a.x+a.w>b.x&&a.y<b.y+b.h&&a.y+a.h>b.y;}

// ── Player ────────────────────────────────────────────────────
struct Player{
    CharType charType=CHAR_ICE;
    float x=300,y=0,vx=0,vy=0;
    bool  ground=false,left=false,locked=false,attacking=false,dmgDealt=false;
    int   hp=100; float iframes=0;
    LyraAnim  anim=LA_IDLE; int row=ROW_IDLE;
    WaterAnim wanim=WA_IDLE;
    NBanim    nbanim=NB_IDLE;
    Clip clip;
    // per-player AOE state
    bool  aoeActive=false; float aoeTimer=0,aoeX=0,aoeY=0,aoeR=0,aoeDur=1.0f; bool aoeLeft=false;

    float dW()const{
        if(charType==CHAR_ICE)       return LFW*LSC;
        if(charType==CHAR_WATER)     return WFW*WSC;
        return NBFW*NBSC;
    }
    float dH()const{
        if(charType==CHAR_ICE)       return LFH*LSC;
        if(charType==CHAR_WATER)     return WFH*WSC;
        return NBFH*NBSC;
    }
    float cx()const{return x+dW()*0.5f;}
    float cy()const{return y+dH()*0.5f;}
    HitRect hitbox()const{float dw=dW(),dh=dH(),hw=dw*0.28f,hh=dh*0.50f;return{x+dw*0.5f-hw*0.5f,y+dh*0.50f,hw,hh};}

    void setAnim(LyraAnim a,bool force=false){
        if(locked&&!force) return; if(anim==a&&!locked) return;
        anim=a;locked=false;attacking=false;dmgDealt=false;
        switch(a){
            case LA_IDLE:   row=ROW_IDLE;   clip.set(FRM_IDLE, 0.14f,true);  break;
            case LA_RUN:    row=ROW_RUN;    clip.set(FRM_RUN,  0.09f,true);  break;
            case LA_DASH:   row=ROW_DASH;   clip.set(FRM_DASH, 0.07f,false); locked=true; break;
            case LA_RANGED: row=ROW_RANGED; clip.set(FRM_RANGED,0.08f,false);locked=true;attacking=true; break;
            case LA_MELEE:  row=ROW_MELEE;  clip.set(FRM_MELEE,0.07f,false); locked=true;attacking=true; break;
        }
    }
    void setWAnim(WaterAnim a,bool force=false){
        if(locked&&!force) return; if(wanim==a&&!locked) return;
        const WaterAnimDef& d=WA[a]; wanim=a; locked=!d.loop; attacking=d.attack; dmgDealt=false;
        clip.set(d.frames,d.spd,d.loop);
    }
    void setNBAnim(NBanim a,bool force=false){
        if(locked&&!force) return; if(nbanim==a&&!locked) return;
        const NBAnimDef& d=NBA[a]; nbanim=a; locked=!d.loop; attacking=d.attack; dmgDealt=false;
        // Use slower speed for idle animation when debug is on
        float speed=d.spd;
        if(a==NB_IDLE&&debugNBIdle) speed=NB_IDLE_SLOW;
        clip.set(d.frames,speed,d.loop);
    }
};

// ── Demon Slime ───────────────────────────────────────────────
static const int D_IDLE_F=6,D_WALK_F=12,D_ATK_F=15,D_HIT_F=5,D_DEATH_F=22;
static const float DSC=NORM_CHAR_H/160.0f; // demon frame height=160, normalized to NORM_CHAR_H
static Texture2D dIdle[D_IDLE_F],dWalk[D_WALK_F],dAtk[D_ATK_F],dHit[D_HIT_F],dDeath[D_DEATH_F];
enum DState{DS_PATROL,DS_CHASE,DS_ATTACK,DS_HIT,DS_DEAD};
enum DAnim {DA_IDLE,  DA_WALK, DA_ATK,  DA_HIT, DA_DEAD};
struct Demon{
    float x=0,y=0,vx=0,vy=0; bool ground=false,left=true,locked=false;
    int hp=60,maxHp=60; float atkCD=0,atkHitCD=0,patrolT=0,patrolDir=-1;
    DState state=DS_PATROL; DAnim danim=DA_IDLE; Clip clip;
    float dW()const{return 288*DSC;} float dH()const{return 160*DSC;}
    float cx()const{return x+dW()*0.5f;} bool alive()const{return state!=DS_DEAD;}
    HitRect hitbox()const{float dw=dW(),dh=dH(),hw=dw*0.52f,hh=dh*0.68f;return{x+dw*0.5f-hw*0.5f,y+dh*0.32f,hw,hh};}
    void setDA(DAnim da,int f,float spd,bool lp){if(danim==da&&!clip.done) return;danim=da;clip.set(f,spd,lp);locked=!lp;}
};

// ── NightBorne Enemy ──────────────────────────────────────────
struct NBEnemy{
    float x=0,y=0,vx=0,vy=0; bool ground=false,left=true,locked=false,dead=false;
    int hp=80,maxHp=80; float atkCD=0,atkHitCD=0,patrolT=0,patrolDir=-1;
    DState state=DS_PATROL; NBanim danim=NB_IDLE; Clip clip;
    float dW()const{return NBFW*NBSC;} float dH()const{return NBFH*NBSC;}
    float cx()const{return x+dW()*0.5f;} bool alive()const{return !dead;}
    HitRect hitbox()const{float dw=dW(),dh=dH(),hw=dw*0.55f,hh=dh*0.72f;return{x+dw*0.5f-hw*0.5f,y+dh*0.28f,hw,hh};}
    void setDA(NBanim da,bool force=false){
        if(!force&&danim==da&&!clip.done) return;
        const NBAnimDef& d=NBA[da];danim=da;clip.set(d.frames,d.spd,d.loop);locked=!d.loop;
    }
};


static const int DN=3,NBEN=2;

// ── Obelisk/Flying Stone Boss (Level 3) ────────────────────────
struct ObeliskBoss{
    float x=WORLD_W*0.75f,y=GROUND_Y;  // Right side, ground level
    int hp=200,maxHp=200;
    bool destroyed=false;
    Texture2D sprite;
    Clip clip;  // For animation
    int frame=0;  // Current frame
    // Sprite sheet: 13 frames in one row, 2600x400 total, 200x400 per frame
    static constexpr int FRAME_W=200, FRAME_H=400;  // Each frame dimensions (2600/13=200)
    static constexpr int TOTAL_FRAMES=13;  // 13 frames total
    float dW()const{return 100.0f;} float dH()const{return 125.0f;}  // Render size
};
static ObeliskBoss obelisk;
static bool obeliskActive=false;  // Only show obelisk after cutscene 2

// ── Level Configuration ────────────────────────────────────────
static const int L1_DEMON=2, L1_NBE=1;

// ── Background ────────────────────────────────────────────────
static const int NL=12; static Texture2D bgTex[NL];
static const char* bgFiles[NL]={"Background layers/Layer_0011_0.png","Background layers/Layer_0010_1.png","Background layers/Layer_0009_2.png","Background layers/Layer_0008_3.png","Background layers/Layer_0007_Lights.png","Background layers/Layer_0006_4.png","Background layers/Layer_0005_5.png","Background layers/Layer_0004_Lights.png","Background layers/Layer_0003_6.png","Background layers/Layer_0002_7.png","Background layers/Layer_0001_8.png","Background layers/Layer_0000_9.png"};
static const float bgPar[NL]={0,0.02f,0.05f,0.10f,0.12f,0.18f,0.25f,0.28f,0.33f,0.40f,0.48f,0.55f};
// Level 2 & 3 backgrounds — The Dawn (8 parallax layers, 1=sky .. 8=foreground)
static const int NL2=8; static Texture2D bgTexL2[NL2];
static const char* bgFilesL2[NL2]={"The Dawn/The Dawn/Layers/1.png","The Dawn/The Dawn/Layers/2.png","The Dawn/The Dawn/Layers/3.png","The Dawn/The Dawn/Layers/4.png","The Dawn/The Dawn/Layers/5.png","The Dawn/The Dawn/Layers/6.png","The Dawn/The Dawn/Layers/7.png","The Dawn/The Dawn/Layers/8.png"};
static const float bgParL2[NL2]={0,0.05f,0.10f,0.15f,0.20f,0.30f,0.42f,0.55f};
// Level 3 reuses The Dawn layers
static const int NL3=NL2; static Texture2D bgTexL3[NL3];
static const char*const* bgFilesL3=bgFilesL2;  // same folder
static const float*const bgParL3=bgParL2;

static void DrawBg(Texture2D& t,float camX,float f){
    float sc=(float)SH/t.height,w=t.width*sc,off=fmodf(camX*f,w);if(off<0) off+=w;
    for(float sx=-off;sx<SW;sx+=w) DrawTexturePro(t,{0,0,(float)t.width,(float)t.height},{sx,0,w,(float)SH},{0,0},0,WHITE);
}
static void DrawHPBar(float x,float y,float w,int hp,int mx,Color c){
    DrawRectangle((int)x,(int)y,(int)w,8,{30,30,30,210});
    DrawRectangle((int)x,(int)y,(int)(w*(float)hp/mx),8,c);
    DrawRectangleLines((int)x,(int)y,(int)w,8,{200,200,200,160});
}
static bool DrawBtn(const char* lbl,float cx,float cy,float bw,float bh,int fs){
    Rectangle r={cx-bw*0.5f,cy-bh*0.5f,bw,bh};
    bool hov=CheckCollisionPointRec(GetMousePosition(),r);
    DrawRectangleRec(r,hov?Color{255,255,255,50}:Color{0,0,0,120});
    DrawRectangleLinesEx(r,2,hov?Color{255,220,100,255}:Color{180,180,180,160});
    DrawText(lbl,(int)(cx-MeasureText(lbl,fs)*0.5f),(int)(cy-fs*0.5f),fs,hov?Color{255,220,100,255}:WHITE);
    return hov&&IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
}
static bool DrawBtnHL(const char* lbl,float cx,float cy,float bw,float bh,int fs,bool sel){
    Rectangle r={cx-bw*0.5f,cy-bh*0.5f,bw,bh};
    bool hov=CheckCollisionPointRec(GetMousePosition(),r)||sel;
    DrawRectangleRec(r,hov?Color{255,255,255,50}:Color{0,0,0,120});
    DrawRectangleLinesEx(r,2,hov?Color{255,220,100,255}:Color{180,180,180,160});
    DrawText(lbl,(int)(cx-MeasureText(lbl,fs)*0.5f),(int)(cy-fs*0.5f),fs,hov?Color{255,220,100,255}:WHITE);
    return (hov&&IsMouseButtonPressed(MOUSE_BUTTON_LEFT));
}

// ── Reset ─────────────────────────────────────────────────────
static void ResetPlayer(Player& p,CharType ct,float sx=300){
    CharType saved=ct; p={}; p.charType=saved; p.x=sx;
    float gh=(ct==CHAR_ICE)?LFH*LSC:(ct==CHAR_WATER)?WFH*WSC:NBFH*NBSC;
    p.y=GROUND_Y-gh; p.hp=100;
    if(ct==CHAR_ICE){p.anim=LA_IDLE;p.row=ROW_IDLE;p.clip.set(FRM_IDLE,0.14f,true);}
    else if(ct==CHAR_WATER){p.wanim=WA_IDLE;p.clip.set(WA[WA_IDLE].frames,WA[WA_IDLE].spd,true);}
    else{p.nbanim=NB_IDLE;p.clip.set(NBA[NB_IDLE].frames,NBA[NB_IDLE].spd,true);}
}
static void ResetDemon(Demon& d,float wx,float pd){
    d={};d.x=wx;d.y=GROUND_Y-d.dH();d.hp=d.maxHp=60;d.left=(pd<0);d.patrolDir=pd;d.clip.set(D_IDLE_F,0.14f,true);
}
static void ResetNBE(NBEnemy& e,float wx,float pd){
    e={};e.x=wx;e.y=GROUND_Y-e.dH();e.hp=e.maxHp=80;e.left=(pd<0);e.patrolDir=pd;e.clip.set(NBA[NB_IDLE].frames,NBA[NB_IDLE].spd,true);
}
// ── Char colour helper ────────────────────────────────────────
static Color CharCol(CharType ct){
    if(ct==CHAR_ICE)       return {55,165,255,255};
    if(ct==CHAR_WATER)     return {0,220,255,255};
    return {180,80,255,255};
}
static const char* CharName(CharType ct){
    if(ct==CHAR_ICE) return "ICE"; if(ct==CHAR_WATER) return "WATER";
    return "NIGHTBORNE";
}

// ─────────────────────────────────────────────────────────────
int main()
{
    InitWindow(SW,SH,"Deadline — Forest Arena");
    SetExitKey(KEY_NULL); // disable default ESC-closes-window; we handle ESC ourselves
    SetTargetFPS(60); ToggleFullscreen(); InitAudioDevice();

    openingMusic=LoadMusicStream("Openingmusic.mp3");
    SetMusicVolume(openingMusic,musicVol); PlayMusicStream(openingMusic);

    #define ICE_SFX "Ice Attacks - WAV Files/"
    sndMelee  =LoadSound(ICE_SFX"Ice - Cast Impact/EM_ICE_CAST_IMPACT_HARD_01.wav");
    sndRanged =LoadSound(ICE_SFX"Ice - Cast Launch/EM_ICE_CAST_LAUNCH_01.wav");
    sndDash   =LoadSound(ICE_SFX"Ice - Cast Spell/EM_ICE_CAST_SPELL_SOFT_01.wav");
    sndDemonHit=LoadSound("demon boss hit sound.mp3");

    #define KINICH "gi-50-audio-patch-6bd21f9f949d7860adbbc0679013bede94db61ad/GeneratedSoundBanks/new_files/VO_gameplay/VO_kinich/"
    #define KACHINA "gi-50-audio-patch-6bd21f9f949d7860adbbc0679013bede94db61ad/GeneratedSoundBanks/new_files/VO_gameplay/VO_kachina/"
    #define MUALANI "gi-50-audio-patch-6bd21f9f949d7860adbbc0679013bede94db61ad/GeneratedSoundBanks/new_files/VO_gameplay/VO_mualani/"

    // Load Kinich voice pack (male: Solaris, NightBorne)
    sndKinichAtk[0] =LoadSound(KINICH  "vo_kinich_battle_attackLight_01.mp3");
    sndKinichAtk[1] =LoadSound(KINICH  "vo_kinich_battle_attackLight_02.mp3");
    sndKinichHit[0] =LoadSound(KINICH  "vo_kinich_battle_hit_L_01.mp3");
    sndKinichHit[1] =LoadSound(KINICH  "vo_kinich_battle_hit_L_02.mp3");

    // Load Kachina voice pack (female: Lyra, Water)
    sndKachinaAtk[0] =LoadSound(KACHINA "vo_kachina_battle_attackLight_02.mp3");
    sndKachinaAtk[1] =LoadSound(KACHINA "vo_kachina_battle_attackLight_03.mp3");
    sndKachinaHit[0] =LoadSound(KACHINA "vo_kachina_battle_hit_L_01.mp3");
    sndKachinaHit[1] =LoadSound(KACHINA "vo_kachina_battle_hit_L_02.mp3");

    // Legacy sounds for compatibility
    sndKAtk  =LoadSound(KINICH  "vo_kinich_battle_attackLight_01.mp3");
    sndKHeavy=LoadSound(KINICH  "vo_kinich_battle_attackHeavy_01.mp3");
    sndMAtk  =LoadSound(MUALANI "vo_mualani_battle_attackLight_01.mp3");
    sndMHit  =LoadSound(MUALANI "vo_mualani_battle_hit_H_01.mp3");

    for(int i=0;i<NL;i++){bgTex[i]=LoadTexture(bgFiles[i]);SetTextureFilter(bgTex[i],TEXTURE_FILTER_BILINEAR);}
    // Load The Dawn backgrounds (Level 2 & 3)
    for(int i=0;i<NL2;i++){bgTexL2[i]=LoadTexture(bgFilesL2[i]);SetTextureFilter(bgTexL2[i],TEXTURE_FILTER_BILINEAR);}
    for(int i=0;i<NL3;i++) bgTexL3[i]=bgTexL2[i];  // share textures
    Texture2D menuBg=LoadTexture("Background layers/main menu/main menu.png");
    Texture2D layer3=LoadTexture("Background layers/main menu/layer_3.png");
    SetTextureFilter(menuBg,TEXTURE_FILTER_BILINEAR); SetTextureFilter(layer3,TEXTURE_FILTER_BILINEAR);
    float L3W=layer3.width*(90.0f/layer3.height),L3Y=(float)SH-90,L3SCX=0;

    Texture2D lyraSheet =LoadStripMagenta("lyrasheet.png");
    Texture2D waterSheet=LoadTexture("water_FREE_SpriteSheet_288x128.png");
    SetTextureFilter(waterSheet,TEXTURE_FILTER_POINT);
    Texture2D nbSheet   =LoadTexture("NightBorne.png"); SetTextureFilter(nbSheet,  TEXTURE_FILTER_POINT);
    // Load Level 3 Obelisk sprite
    obelisk.sprite=LoadTexture("flying stone/FlyingObelisk_no_lightnings_no_letter.png"); SetTextureFilter(obelisk.sprite,TEXTURE_FILTER_POINT);
    joystickTex=LoadTexture("joystick.png");SetTextureFilter(joystickTex,TEXTURE_FILTER_BILINEAR);

    #define DP "boss_demon_slime_FREE_v1.0/boss_demon_slime_FREE_v1.0/individual sprites/"
    LoadSeq(dIdle,D_IDLE_F,DP"01_demon_idle/demon_idle_%d.png");
    LoadSeq(dWalk,D_WALK_F,DP"02_demon_walk/demon_walk_%d.png");
    LoadSeq(dAtk, D_ATK_F, DP"03_demon_cleave/demon_cleave_%d.png");
    LoadSeq(dHit, D_HIT_F, DP"04_demon_take_hit/demon_take_hit_%d.png");
    LoadSeq(dDeath,D_DEATH_F,DP"05_demon_death/demon_death_%d.png");

    // Eleonore idle + shadow frames
    #define EL_PATH "EleonoreAndJoanna/Sprites/Eleonore/Idle/"
    for(int i=0;i<EL_IDLE_F;i++){
        char buf[256]; snprintf(buf,256,EL_PATH"Idle%d.png",i+1);
        elIdle[i]=LoadTexture(buf); SetTextureFilter(elIdle[i],TEXTURE_FILTER_POINT);
    }
    for(int i=0;i<EL_IDLE_F;i++){
        char buf[256]; snprintf(buf,256,EL_PATH"Shadow/Shadow%d.png",i+1);
        elShadow[i]=LoadTexture(buf); SetTextureFilter(elShadow[i],TEXTURE_FILTER_POINT);
    }
    witchTalk=LoadMusicStream("witchtalk.mp3");
    SetMusicVolume(witchTalk,1.0f);

    // ── New level audio ──────────────────────────────────────
    nextLevelMusic=LoadMusicStream("nextlevel.mp3");
    witchFinalTalk=LoadMusicStream("witchfinaltalk.mp3");
    witchDeathTalk=LoadMusicStream("witchdeathtalk.mp3");
    SetMusicVolume(nextLevelMusic,1.0f);
    SetMusicVolume(witchFinalTalk,1.0f);
    SetMusicVolume(witchDeathTalk,1.0f);

    Player players[3];
    // Default chars (overwritten on select)
    players[0].charType=CHAR_ICE;
    players[1].charType=CHAR_WATER;
    players[2].charType=CHAR_NIGHTBORNE;
    for(int i=0;i<3;i++) ResetPlayer(players[i],players[i].charType,300+i*400.0f);

    Demon demons[DN]; ResetDemon(demons[0],900,-1);ResetDemon(demons[1],1500,1);ResetDemon(demons[2],2200,-1);
    NBEnemy nbe[NBEN]; ResetNBE(nbe[0],1200,1);ResetNBE(nbe[1],2000,-1);

    float camX=0;
    const float WALK_SPD=180,DASH_SPD=420,D_WALK=80,D_CHASE=140,D_DETECT=500,D_ATKRNG=210,L_MEL=170,L_RNG=400;
    const float BW=320,BH=60,BCX=SW*0.5f; const int BFS=28;
    const float PW=400,PH=280,PX=BCX-PW*0.5f,PY=SH*0.5f-PH*0.5f-20;

    float cpTimer=0; int cpI=0,cpW=0,cpNB=0;

    // helper: start game
    auto startGame=[&](){
        musicFadingOut=true;fadeTimer=0;
        obeliskActive=false;  // Reset - obelisk only appears after cutscene 2
        if(!moreLevelsMode) currentLevel=1;  // Keep currentLevel if in More Levels mode
        for(int i=0;i<numPlayers;i++) ResetPlayer(players[i],players[i].charType,300+i*400.0f);
        ResetDemon(demons[0],900,-1);ResetDemon(demons[1],1500,1);ResetDemon(demons[2],2200,-1);
        ResetNBE(nbe[0],1200,1);ResetNBE(nbe[1],2000,-1);
        // Setup enemies for current level
        if(currentLevel==1){demons[2].state=DS_DEAD;nbe[1].dead=true;} // Level 1: 2 demons + 1 NB
        else if(currentLevel>=2&&!moreLevelsMode){
            // Main campaign: all enemies killed here, cutscene will respawn 2 demons
            demons[0].state=DS_DEAD;demons[1].state=DS_DEAD;demons[2].state=DS_DEAD;
            nbe[0].dead=true;nbe[1].dead=true;
        } else if(currentLevel==2&&moreLevelsMode){
            // More Levels – Level 2 (The Dawn): 2 demons + 1 nightborne
            demons[2].state=DS_DEAD;  // only 2 demons active
            nbe[1].dead=true;         // only 1 nightborne
        } else if(currentLevel==3&&moreLevelsMode){
            // More Levels – Level 3 (The Dawn): 3 demons + 2 nightbornes (all active)
        }
        // Don't initialize obelisk here - it only appears after cutscene 2
        camX=0;
        // Reset & launch cutscene (only for main campaign)
        if(!moreLevelsMode){
            csElFrame=0;csElTimer=0;csElBobTime=0;
            csDialogLine=0;csDialogChar=0;csTypingTimer=0;csLineTimer=0;
            // Distribute audio length proportionally across dialogue lines
            float totalLen=GetMusicTimeLength(witchTalk);
            if(totalLen<=0) totalLen=21.0f; // fallback
            int charTotals=0; int charCounts[CS_LINE_COUNT]={0};
            for(int i=0;i<CS_LINE_COUNT;i++){charCounts[i]=(int)strlen(csLines[i]);charTotals+=charCounts[i];}
            for(int i=0;i<CS_LINE_COUNT;i++) csLineDurations[i]=(charTotals>0)?(totalLen*(float)charCounts[i]/charTotals):5.0f;
            StopMusicStream(witchTalk);
            PlayMusicStream(witchTalk);
            witchTalkActive=true;
            appState=CUTSCENE_INTRO;
        } else {
            // More Levels mode: go straight to gameplay
            appState=GAME_PLAYING;
            PlayMusicStream(openingMusic);
            musicVol=1.0f;SetMusicVolume(openingMusic,1.0f);
        }
    };

    // helper: nearest player cx to enemy
    auto nearPCX=[&](float ex)->float{
        float best=players[0].cx(),bd=fabsf(best-ex);
        for(int i=1;i<numPlayers;i++){float d=fabsf(players[i].cx()-ex);if(d<bd){bd=d;best=players[i].cx();}}
        return best;
    };
    auto nearPIdx=[&](float ex)->int{
        int bi=0;float bd=fabsf(players[0].cx()-ex);
        for(int i=1;i<numPlayers;i++){float d=fabsf(players[i].cx()-ex);if(d<bd){bd=d;bi=i;}}
        return bi;
    };

    auto drawMenuBG=[&](unsigned char dimA=255){
        DrawTexturePro(menuBg,{0,0,(float)menuBg.width,(float)menuBg.height},{0,0,(float)SW,(float)SH},{0,0},0,{dimA,dimA,dimA,255});
        for(float sx=-L3SCX;sx<SW;sx+=L3W) DrawTexturePro(layer3,{0,0,(float)layer3.width,(float)layer3.height},{sx,L3Y,L3W,90},{0,0},0,WHITE);
    };

    while(!WindowShouldClose())
    {
        float dt=GetFrameTime(); if(dt>0.05f) dt=0.05f;

        // Music
        if(!musicFadingOut) UpdateMusicStream(openingMusic);
        else{
            fadeTimer+=dt;float t=fadeTimer/FADE_DUR;
            if(t>=1.0f){musicFadingOut=false;StopMusicStream(openingMusic);SetMusicVolume(openingMusic,0);}
            else{musicVol=1-t;SetMusicVolume(openingMusic,musicVol);UpdateMusicStream(openingMusic);}
        }
        if(witchTalkActive) UpdateMusicStream(witchTalk);
        L3SCX+=120*dt; if(L3SCX>=L3W) L3SCX-=L3W;
        cpTimer+=dt;if(cpTimer>=0.12f){cpTimer-=0.12f;cpI=(cpI+1)%FRM_IDLE;cpW=(cpW+1)%WA[WA_IDLE].frames;cpNB=(cpNB+1)%NBA[NB_IDLE].frames;}

        // ════════════════ MENU MAIN ════════════════════════════
        if(appState==MENU_MAIN){
            if(IsKeyPressed(KEY_ESCAPE)||IsKeyPressed(p1Keys.keys[10])) ToggleFullscreen();
            // Navigation
            bool gpMenu=IsGamepadAvailable(0);
            bool navDown=IsKeyPressed(KEY_DOWN)||IsKeyPressed(KEY_S)||(gpMenu&&IsGamepadButtonPressed(0,GAMEPAD_BUTTON_LEFT_FACE_DOWN));
            bool navUp=IsKeyPressed(KEY_UP)||IsKeyPressed(KEY_W)||(gpMenu&&IsGamepadButtonPressed(0,GAMEPAD_BUTTON_LEFT_FACE_UP));
            bool navOk=IsKeyPressed(KEY_ENTER)||IsKeyPressed(KEY_KP_ENTER)||(gpMenu&&IsGamepadButtonPressed(0,GAMEPAD_BUTTON_RIGHT_FACE_DOWN));
            if(navDown) menuCurSel=(menuCurSel+1)%3;
            if(navUp) menuCurSel=(menuCurSel+2)%3;
            BeginDrawing();ClearBackground(BLACK);drawMenuBG();
            DrawRectangle((int)PX,(int)PY,(int)PW,(int)PH,{0,0,0,160});
            DrawRectangleLinesEx({PX,PY,PW,PH},2,{180,180,180,120});
            DrawText("DEADLINE",(int)(BCX-MeasureText("DEADLINE",42)*0.5f),(int)(PY+18),42,{255,220,100,255});
            float b1=PY+100,b2=b1+BH+16,b3=b2+BH+16;
            if(DrawBtnHL("New Game",BCX,b1,BW,BH,BFS,menuCurSel==0)||(navOk&&menuCurSel==0)){menuCurSel=0;appState=MENU_NEWGAME;}
            // Continue — load save if it exists
            {bool contHov=(DrawBtnHL(HasSave()?"Continue":"No Save file found",BCX,b2,BW,BH,BFS,menuCurSel==1)||(navOk&&menuCurSel==1));
            if(contHov&&HasSave()){
                SaveData sd{};
                if(ReadSave(sd)){
                    numPlayers=sd.numPlayers<1?1:(sd.numPlayers>2?2:sd.numPlayers);
                    camX=sd.camX;
                    for(int i=0;i<numPlayers;i++){
                        CharType ct=(CharType)sd.pCharType[i];
                        ResetPlayer(players[i],ct,sd.pX[i]);
                        players[i].hp=sd.pHp[i];
                    }
                    for(int i=0;i<DN;i++){ResetDemon(demons[i],sd.dX[i],-1);demons[i].hp=sd.dHp[i];if(sd.dStateInt[i]==(int)DS_DEAD){demons[i].state=DS_DEAD;demons[i].setDA(DA_DEAD,D_DEATH_F,0.07f,false);}}
                    for(int i=0;i<NBEN;i++){ResetNBE(nbe[i],sd.nbeX[i],-1);nbe[i].hp=sd.nbeHp[i];nbe[i].dead=(bool)sd.nbeDead[i];}
                    appState=GAME_PLAYING;
                }
            } else if(contHov&&!HasSave()){menuCurSel=0;appState=MENU_NEWGAME;}}
            if(DrawBtnHL("Options", BCX,b3,BW,BH,BFS,menuCurSel==2)||(navOk&&menuCurSel==2)){rebindTarget=-1;optionsTab=0;menuCurSel=0;optionsPrevState=MENU_MAIN;appState=MENU_OPTIONS;}
            EndDrawing();continue;
        }

        // ════════════════ MENU NEWGAME ═════════════════════════
        if(appState==MENU_NEWGAME){
            bool gpMenu2=IsGamepadAvailable(0);
            if(IsKeyPressed(KEY_ESCAPE)||IsKeyPressed(p1Keys.keys[10])||
               (gpMenu2&&IsGamepadButtonPressed(0,GAMEPAD_BUTTON_RIGHT_FACE_RIGHT))){menuCurSel=0;appState=MENU_MAIN;}
            // Navigation (D-pad only for buttons — axis would fire every frame)
            bool gpMenu=IsGamepadAvailable(0);
            bool navDown=IsKeyPressed(KEY_DOWN)||IsKeyPressed(KEY_S)||(gpMenu&&IsGamepadButtonPressed(0,GAMEPAD_BUTTON_LEFT_FACE_DOWN));
            bool navUp=IsKeyPressed(KEY_UP)||IsKeyPressed(KEY_W)||(gpMenu&&IsGamepadButtonPressed(0,GAMEPAD_BUTTON_LEFT_FACE_UP));
            bool navOk=IsKeyPressed(KEY_ENTER)||IsKeyPressed(KEY_KP_ENTER)||(gpMenu&&IsGamepadButtonPressed(0,GAMEPAD_BUTTON_RIGHT_FACE_DOWN));
            if(navDown) menuCurSel=(menuCurSel+1)%3;
            if(navUp) menuCurSel=(menuCurSel+2)%3; // 3-item list
            BeginDrawing();ClearBackground(BLACK);drawMenuBG(200);
            float pH2=300,pY2=SH*0.5f-pH2*0.5f-20;
            DrawRectangle((int)PX,(int)pY2,(int)PW,(int)pH2,{0,0,0,160});
            DrawRectangleLinesEx({PX,pY2,PW,pH2},2,{180,180,180,120});
            DrawText("Select Mode",(int)(BCX-MeasureText("Select Mode",32)*0.5f),(int)(pY2+18),32,{255,220,100,255});
            float b1=pY2+90,b2=b1+BH+20,b3=b2+BH+20;
            if(DrawBtnHL("Single Player",BCX,b1,BW,BH,BFS,menuCurSel==0)||(navOk&&menuCurSel==0)){mpInputFlow=false;menuInputSel=0;menuCurSel=0;moreLevelsMode=false;appState=MENU_INPUT_SELECT;}
            if(DrawBtnHL("Multiplayer",  BCX,b2,BW,BH,BFS,menuCurSel==1)||(navOk&&menuCurSel==1)){menuCurSel=0;appState=MENU_MULTIPLAYER;}
            if(DrawBtnHL("More Levels",  BCX,b3,BW,BH,BFS,menuCurSel==2)||(navOk&&menuCurSel==2)){menuCurSel=0;moreLevelsMode=true;mpInputFlow=false;menuInputSel=0;appState=MENU_MORE_LEVELS;}
            EndDrawing();continue;
        }

        // ════════════════ MULTIPLAYER ══════════════════════════
        if(appState==MENU_MULTIPLAYER){
            bool gpMenu3=IsGamepadAvailable(0);
            if(IsKeyPressed(KEY_ESCAPE)||IsKeyPressed(p1Keys.keys[10])||
               (gpMenu3&&IsGamepadButtonPressed(0,GAMEPAD_BUTTON_RIGHT_FACE_RIGHT))){menuCurSel=0;appState=MENU_NEWGAME;}
            // Navigation
            bool gpMenu=IsGamepadAvailable(0);
            bool navOk=IsKeyPressed(KEY_ENTER)||IsKeyPressed(KEY_KP_ENTER)||(gpMenu&&IsGamepadButtonPressed(0,GAMEPAD_BUTTON_RIGHT_FACE_DOWN));
            menuCurSel=0; // only one button
            BeginDrawing();ClearBackground(BLACK);drawMenuBG(200);
            float pH3=240,pY3=SH*0.5f-pH3*0.5f-20;
            DrawRectangle((int)PX,(int)pY3,(int)PW,(int)pH3,{0,0,0,160});
            DrawRectangleLinesEx({PX,pY3,PW,pH3},2,{180,180,180,120});
            DrawText("Multiplayer",(int)(BCX-MeasureText("Multiplayer",32)*0.5f),(int)(pY3+18),32,{255,220,100,255});
            float b1=pY3+90;
            if(DrawBtnHL("2 Players",BCX,b1,BW,BH,BFS,menuCurSel==0)||(navOk&&menuCurSel==0)){numPlayers=2;mpInputFlow=true;menuInputSel=0;charSelectPhase=0;appState=MENU_INPUT_SELECT;}
            EndDrawing();continue;
        }

        // ════════════════ MENU MORE LEVELS ════════════════════════
        if(appState==MENU_MORE_LEVELS){
            bool gpMenuML=IsGamepadAvailable(0);
            if(IsKeyPressed(KEY_ESCAPE)||IsKeyPressed(p1Keys.keys[10])||
               (gpMenuML&&IsGamepadButtonPressed(0,GAMEPAD_BUTTON_RIGHT_FACE_RIGHT))){menuCurSel=0;appState=MENU_NEWGAME;}
            bool gpMenu=IsGamepadAvailable(0);
            bool navDown=IsKeyPressed(KEY_DOWN)||IsKeyPressed(KEY_S)||(gpMenu&&IsGamepadButtonPressed(0,GAMEPAD_BUTTON_LEFT_FACE_DOWN));
            bool navUp=IsKeyPressed(KEY_UP)||IsKeyPressed(KEY_W)||(gpMenu&&IsGamepadButtonPressed(0,GAMEPAD_BUTTON_LEFT_FACE_UP));
            bool navOk=IsKeyPressed(KEY_ENTER)||IsKeyPressed(KEY_KP_ENTER)||(gpMenu&&IsGamepadButtonPressed(0,GAMEPAD_BUTTON_RIGHT_FACE_DOWN));
            if(navDown) menuCurSel=(menuCurSel+1)%2;
            if(navUp) menuCurSel=(menuCurSel+1)%2; // 2-item list
            BeginDrawing();ClearBackground(BLACK);drawMenuBG(200);
            float pHML=240,pYML=SH*0.5f-pHML*0.5f-20;
            DrawRectangle((int)PX,(int)pYML,(int)PW,(int)pHML,{0,0,0,160});
            DrawRectangleLinesEx({PX,pYML,PW,pHML},2,{180,180,180,120});
            DrawText("More Levels",(int)(BCX-MeasureText("More Levels",32)*0.5f),(int)(pYML+18),32,{255,220,100,255});
            float bML1=pYML+90,bML2=bML1+BH+20;
            if(DrawBtnHL("Level 2",BCX,bML1,BW,BH,BFS,menuCurSel==0)||(navOk&&menuCurSel==0)){currentLevel=2;numPlayers=1;menuInputSel=0;charSelectPhase=0;appState=MENU_INPUT_SELECT;}
            if(DrawBtnHL("Level 3",BCX,bML2,BW,BH,BFS,menuCurSel==1)||(navOk&&menuCurSel==1)){currentLevel=3;numPlayers=1;menuInputSel=0;charSelectPhase=0;appState=MENU_INPUT_SELECT;}
            EndDrawing();continue;
        }

        // ════════════════ INPUT SELECT ═════════════════════════
        if(appState==MENU_INPUT_SELECT){
            bool gpMenuIS=IsGamepadAvailable(0);
            if(IsKeyPressed(KEY_ESCAPE)||IsKeyPressed(p1Keys.keys[10])||
               (gpMenuIS&&IsGamepadButtonPressed(0,GAMEPAD_BUTTON_RIGHT_FACE_RIGHT)))
                appState=mpInputFlow?MENU_MULTIPLAYER:MENU_NEWGAME;
            // Navigation
            bool gpMenu=IsGamepadAvailable(0);
            bool navLeft=IsKeyPressed(KEY_LEFT)||(gpMenu&&IsGamepadButtonPressed(0,GAMEPAD_BUTTON_LEFT_FACE_LEFT));
            bool navRight=IsKeyPressed(KEY_RIGHT)||(gpMenu&&IsGamepadButtonPressed(0,GAMEPAD_BUTTON_LEFT_FACE_RIGHT));
            bool navOk=IsKeyPressed(KEY_ENTER)||IsKeyPressed(KEY_KP_ENTER)||(gpMenu&&IsGamepadButtonPressed(0,GAMEPAD_BUTTON_RIGHT_FACE_DOWN));
            if(navLeft) menuInputSel=0;
            if(navRight) menuInputSel=1;
            BeginDrawing();ClearBackground(BLACK);drawMenuBG(200);
            // Draw two cards: Keyboard (left) and Gamepad (right)
            float cardW=280,cardH=340,gap=40,totW=cardW*2+gap,startX=BCX-totW*0.5f;
            float cardY=SH*0.5f-cardH*0.5f;
            // Helper to draw icon outline
            auto drawKBIcon=[](float x,float y,float s){
                // Keyboard icon: large rect with smaller rects inside
                DrawRectangleLines((int)(x-s*0.5f),(int)(y-s*0.3f),(int)(s),(int)(s*0.6f),WHITE);
                int nkeys=3,keyW=(int)(s*0.08),keyH=(int)(s*0.08),gapk=(int)(s*0.02);
                float startKX=x-s*0.4f;
                for(int row=0;row<nkeys;row++){
                    for(int col=0;col<10;col++){
                        float kx=startKX+col*(keyW+gapk),ky=y-s*0.25f+row*(keyH+gapk);
                        DrawRectangleLines((int)kx,(int)ky,keyW,keyH,WHITE);
                    }
                }
            };
            auto drawGPIcon=[](float x,float y,float s){
                // Draw joystick texture
                if(joystickTex.id>0){
                    float w=(float)joystickTex.width,h=(float)joystickTex.height;
                    float scale=s/(w>h?w:h);
                    DrawTexturePro(joystickTex,{0,0,w,h},{x-s*0.5f,y-s*0.5f,s,s},{0,0},0,WHITE);
                }
            };
            // Keyboard card (left)
            {
                float cx=startX+cardW*0.5f,cy=cardY+cardH*0.5f;
                Color border=menuInputSel==0?Color{255,220,100,255}:Color{180,180,180,160};
                Color txt=menuInputSel==0?Color{255,220,100,255}:WHITE;
                DrawRectangleLines((int)(cx-cardW*0.5f),(int)(cy-cardH*0.5f),(int)cardW,(int)cardH,border);
                drawKBIcon(cx,cy-40,80);
                DrawText("KEYBOARD",(int)(cx-MeasureText("KEYBOARD",26)*0.5f),(int)(cy+60),26,txt);
                DrawText("Arrow Keys + Enter",(int)(cx-MeasureText("Arrow Keys + Enter",16)*0.5f),(int)(cy+100),16,Color{160,160,160,200});
            }
            // Gamepad card (right)
            {
                float cx=startX+cardW+gap+cardW*0.5f,cy=cardY+cardH*0.5f;
                bool gpDetected=IsGamepadAvailable(0);
                Color border=gpDetected?(menuInputSel==1?Color{255,220,100,255}:Color{180,180,180,160}):Color{100,100,100,160};
                Color txt=gpDetected?(menuInputSel==1?Color{255,220,100,255}:WHITE):Color{100,100,100,255};
                DrawRectangleLines((int)(cx-cardW*0.5f),(int)(cy-cardH*0.5f),(int)cardW,(int)cardH,border);
                // Detection badge
                float badgeX=cx+cardW*0.5f-15,badgeY=cy-cardH*0.5f+15;
                Color badgeColor=gpDetected?Color{50,200,80,255}:Color{100,100,100,255};
                DrawCircle((int)badgeX,(int)badgeY,8,badgeColor);
                if(gpDetected) DrawCircle((int)badgeX,(int)badgeY,5,Color{100,220,130,255});
                drawGPIcon(cx,cy-40,80);
                DrawText("GAMEPAD",(int)(cx-MeasureText("GAMEPAD",26)*0.5f),(int)(cy+60),26,txt);
                DrawText(gpDetected?"Gamepad Detected":"Not Connected",(int)(cx-MeasureText(gpDetected?"Gamepad Detected":"Not Connected",16)*0.5f),(int)(cy+100),16,txt);
            }
            if(navOk){
                p1InputMethod=menuInputSel;
                charSelectPhase=0;
                menuCurSel=0;
                appState=MENU_CHARSELECT;
            }
            EndDrawing();continue;
        }

        // ════════════════ CHAR SELECT ══════════════════════════
        if(appState==MENU_CHARSELECT){
            bool gpMenu=IsGamepadAvailable(0);
            // Gamepad & keyboard navigation
            bool navL=IsKeyPressed(KEY_LEFT) ||(gpMenu&&IsGamepadButtonPressed(0,GAMEPAD_BUTTON_LEFT_FACE_LEFT));
            bool navR=IsKeyPressed(KEY_RIGHT)||(gpMenu&&IsGamepadButtonPressed(0,GAMEPAD_BUTTON_LEFT_FACE_RIGHT));
            bool navOk=IsKeyPressed(KEY_ENTER)||IsKeyPressed(KEY_KP_ENTER)||
                       (gpMenu&&IsGamepadButtonPressed(0,GAMEPAD_BUTTON_RIGHT_FACE_DOWN));
            bool navBack=IsKeyPressed(p1Keys.keys[10])||IsKeyPressed(KEY_ESCAPE)||
                         (gpMenu&&IsGamepadButtonPressed(0,GAMEPAD_BUTTON_RIGHT_FACE_RIGHT));
            if(navL) charSelectCursor=(charSelectCursor+3)%4;
            if(navR) charSelectCursor=(charSelectCursor+1)%4;
            if(navBack){
                if(charSelectPhase>0) charSelectPhase--;
                else{charSelectCursor=0;appState=MENU_INPUT_SELECT;}
            }
            BeginDrawing();ClearBackground(BLACK);drawMenuBG(180);

            char hdr[64]; snprintf(hdr,64,"Player %d — Choose Your Character",charSelectPhase+1);
            DrawText(hdr,(int)(BCX-MeasureText(hdr,32)*0.5f),60,32,{255,220,100,255});

            float cW=390,cH=420,gap=30,totW=cW*4+gap*3,startX=BCX-totW*0.5f;
            float cY=SH*0.5f-cH*0.5f+10;
            Vector2 mouse=GetMousePosition();

            struct CardDef{CharType ct;const char* name;Color nc;const char** lines;int nl;};
            const char* iceL[]={"[P1] WASD Move | J Melee | K Ranged","L Dash | W/Spc Jump"};
            const char* watL[]={"[P1] WASD Move | J Melee | K Ranged","L Dash | U/I/O Skills | P AOE"};
            const char* nbL[] ={"[P1] WASD Move | J Melee | K Ranged","L Dash | P Dark AOE"};
            CardDef cards[3]={
                {CHAR_ICE,       "ICE",       {100,200,255,255},iceL,2},
                {CHAR_WATER,     "WATER",     {0,220,255,255},  watL,2},
                {CHAR_NIGHTBORNE,"NIGHTBORNE",{180,80,255,255}, nbL, 2},
            };

            // Normalised preview height so all chars look same size in cards
            const float PREV_H=180.0f;
            CharType chosen=CHAR_ICE; bool clicked=false;
            for(int ci=0;ci<3;ci++){
                float cx2=startX+ci*(cW+gap);
                CardDef& cd=cards[ci];
                Rectangle r={cx2,cY,cW,cH};
                bool hov=CheckCollisionPointRec(mouse,r)||charSelectCursor==ci;
                bool gpSel=(charSelectCursor==ci);
                Color borderC=gpSel?cd.nc:(hov?cd.nc:Color{80,120,200,140});
                DrawRectangleRec(r,hov?Color{60,140,255,55}:Color{0,0,40,110});
                DrawRectangleLinesEx(r,(gpSel?3:2),borderC);
                // Normalised sprite preview
                float preY=cY+12;
                if(cd.ct==CHAR_ICE){
                    float sc=PREV_H/LFH,pw=LFW*sc;
                    DrawTexturePro(lyraSheet,{(float)(cpI*LFW),(float)(ROW_IDLE*LFH),(float)LFW,(float)LFH},
                        {cx2+cW*0.5f-pw*0.5f,preY,pw,PREV_H},{0,0},0,WHITE);
                }else if(cd.ct==CHAR_WATER){
                    float sc=PREV_H/WFH,pw=WFW*sc;
                    DrawTexturePro(waterSheet,{(float)(cpW*WFW),(float)(WA[WA_IDLE].row*WFH),(float)WFW,(float)WFH},
                        {cx2+cW*0.5f-pw*0.5f,preY,pw,PREV_H},{0,0},0,WHITE);
                }else if(cd.ct==CHAR_NIGHTBORNE){
                    const NBAnimDef& d=NBA[NB_IDLE];float sc=PREV_H/NBFH,pw=NBFW*sc;
                    DrawTexturePro(nbSheet,{(float)((d.col+cpNB)*NBFW),(float)(d.row*NBFH),(float)NBFW,(float)NBFH},
                        {cx2+cW*0.5f-pw*0.5f,preY,pw,PREV_H},{0,0},0,WHITE);
                }
                DrawText(cd.name,(int)(cx2+cW*0.5f-MeasureText(cd.name,24)*0.5f),(int)(cY+cH-104),24,cd.nc);
                for(int li=0;li<cd.nl;li++) DrawText(cd.lines[li],(int)(cx2+10),(int)(cY+cH-72+li*22),12,LIGHTGRAY);
                if(hov&&IsMouseButtonPressed(MOUSE_BUTTON_LEFT)){charSelectCursor=ci;chosen=cd.ct;clicked=true;}
            }
            DrawText("Arrow/D-Pad to browse  |  Enter/A to confirm  |  Back = go back",
                (int)(BCX-MeasureText("Arrow/D-Pad to browse  |  Enter/A to confirm  |  Back = go back",18)*0.5f),
                (int)(cY+cH+14),18,{160,160,160,160});

            // Confirm via keyboard Enter / gamepad A
            if(navOk){ chosen=cards[charSelectCursor].ct; clicked=true; }
            if(clicked){
                players[charSelectPhase].charType=chosen;
                charSelectPhase++;
                if(charSelectPhase>=numPlayers){charSelectPhase=0;startGame();}
            }
            EndDrawing();continue;
        }

        // ════════════════ GAMEPAD BUTTON NAME HELPER ════════════
        auto GamepadBtnName=[](int b)->const char*{
            switch(b){
            case GAMEPAD_BUTTON_RIGHT_FACE_DOWN:  return "A";
            case GAMEPAD_BUTTON_RIGHT_FACE_RIGHT: return "B";
            case GAMEPAD_BUTTON_RIGHT_FACE_LEFT:  return "X";
            case GAMEPAD_BUTTON_RIGHT_FACE_UP:    return "Y";
            case GAMEPAD_BUTTON_LEFT_TRIGGER_1:   return "LB";
            case GAMEPAD_BUTTON_RIGHT_TRIGGER_1:  return "RB";
            case GAMEPAD_BUTTON_LEFT_TRIGGER_2:   return "LT";
            case GAMEPAD_BUTTON_RIGHT_TRIGGER_2:  return "RT";
            case GAMEPAD_BUTTON_MIDDLE_RIGHT:     return "Start";
            case GAMEPAD_BUTTON_MIDDLE_LEFT:      return "Back";
            case GAMEPAD_BUTTON_LEFT_FACE_UP:     return "D-Up";
            case GAMEPAD_BUTTON_LEFT_FACE_DOWN:   return "D-Down";
            case GAMEPAD_BUTTON_LEFT_FACE_LEFT:   return "D-Left";
            case GAMEPAD_BUTTON_LEFT_FACE_RIGHT:  return "D-Right";
            case GAMEPAD_BUTTON_LEFT_THUMB:       return "LS";
            case GAMEPAD_BUTTON_RIGHT_THUMB:      return "RS";
            default: return "?";
            }
        };

        // ════════════════ OPTIONS ══════════════════════════════
        if(appState==MENU_OPTIONS){
            bool gpMenu=IsGamepadAvailable(0);
            bool navLeft =IsKeyPressed(KEY_LEFT) ||(gpMenu&&IsGamepadButtonPressed(0,GAMEPAD_BUTTON_LEFT_FACE_LEFT));
            bool navRight=IsKeyPressed(KEY_RIGHT)||(gpMenu&&IsGamepadButtonPressed(0,GAMEPAD_BUTTON_LEFT_FACE_RIGHT));
            bool navBackOpt=IsKeyPressed(p1Keys.keys[10])||IsKeyPressed(KEY_ESCAPE)||
                            (gpMenu&&IsGamepadButtonPressed(0,GAMEPAD_BUTTON_RIGHT_FACE_RIGHT));
            // Tab click with mouse (3 tabs)
            {
                float ty=SH*0.5f-262;
                float tx[3]={BCX-280,BCX,BCX+280};
                for(int t=0;t<3;t++){
                    Rectangle r={tx[t]-100,ty-4,200,32};
                    if(CheckCollisionPointRec(GetMousePosition(),r)&&IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) optionsTab=t;
                }
            }
            // Handle rebind — P1
            if(rebindTarget>=0){
                int kp=GetKeyPressed();
                if(kp>0&&kp!=KEY_ESCAPE){p1Keys.keys[rebindTarget]=kp;rebindTarget=-1;}
                else if(kp==KEY_ESCAPE) rebindTarget=-1;
            // Handle rebind — P2
            } else if(rebindTargetP2>=0){
                int kp=GetKeyPressed();
                if(kp>0&&kp!=KEY_ESCAPE){p2Keys.keys[rebindTargetP2]=kp;rebindTargetP2=-1;}
                else if(kp==KEY_ESCAPE) rebindTargetP2=-1;
            } else if(gpRebindTarget>=0&&gpMenu){
                int gb=GetGamepadButtonPressed();
                if(gb>0&&gb!=GAMEPAD_BUTTON_MIDDLE_LEFT){p1Gamepad.buttons[gpRebindTarget]=gb;gpRebindTarget=-1;}
                else if(navBackOpt) gpRebindTarget=-1;
            } else {
                if(navBackOpt) appState=optionsPrevState;
                if(navLeft)  optionsTab=(optionsTab+2)%3;
                if(navRight) optionsTab=(optionsTab+1)%3;
            }
            BeginDrawing();ClearBackground(BLACK);drawMenuBG(160);
            DrawRectangle((int)(BCX-420),(int)(SH*0.5f-320),840,660,{0,0,0,185});
            DrawRectangleLinesEx({BCX-420,SH*0.5f-320,840,660},2,{180,180,180,120});
            DrawText("Configure Controls",(int)(BCX-MeasureText("Configure Controls",26)*0.5f),(int)(SH*0.5f-308),26,{255,220,100,255});
            DrawLine((int)(BCX-400),(int)(SH*0.5f-278),(int)(BCX+400),(int)(SH*0.5f-278),{100,80,60,160});
            // 3-tab bar: P1 Keys | P2 Keys | Gamepad
            {
                const char* tabNames[3]={"P1 Keys","P2 Keys","Gamepad"};
                float tx[3]={BCX-280,BCX,BCX+280};
                float ty=SH*0.5f-262;
                for(int t=0;t<3;t++){
                    bool sel=(optionsTab==t);
                    Color tc=sel?Color{255,220,100,255}:Color{160,160,160,200};
                    int tw=MeasureText(tabNames[t],20);
                    DrawText(tabNames[t],(int)(tx[t]-tw*0.5f),(int)ty,20,tc);
                    if(sel) DrawLine((int)(tx[t]-tw*0.5f-5),(int)(ty+25),(int)(tx[t]+tw*0.5f+5),(int)(ty+25),Color{255,220,100,200});
                }
            }
            // Helper lambda: draw one key-binding row
            auto drawKeyRow=[&](int i,float kx,float ky,float rowH,const char* label,int curKey,int& tgt){
                bool active=(tgt==i);
                Color bc=active?Color{255,220,100,40}:Color{0,0,0,80};
                Color lc=active?Color{255,220,100,255}:LIGHTGRAY;
                DrawRectangle((int)kx,(int)(ky-4),640,(int)rowH,bc);
                DrawRectangleLinesEx({kx,ky-4,640,rowH},1,active?Color{255,220,100,200}:Color{100,100,100,100});
                DrawText(label,(int)kx+8,(int)ky,18,lc);
                const char* kname=active?"Press a key...":KeyStr(curKey);
                DrawText(kname,(int)(kx+640-MeasureText(kname,18)-8),(int)ky,18,active?Color{255,220,100,255}:Color{100,220,255,255});
                Rectangle btn={kx,ky-4,640,rowH};
                if(!active&&CheckCollisionPointRec(GetMousePosition(),btn)&&IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) tgt=i;
            };

            if(optionsTab==0){
                // ── P1 Keyboard bindings (11 keys) ──
                DrawText("P1 Keys — click row, press new key",(int)(BCX-MeasureText("P1 Keys — click row, press new key",18)*0.5f),(int)(SH*0.5f-232),18,Color{220,200,100,255});
                for(int i=0;i<11;i++){
                    float ky=SH*0.5f-200+i*44.0f;
                    drawKeyRow(i,BCX-320.0f,ky,40.0f,keyLabels[i],p1Keys.keys[i],rebindTarget);
                }
            } else if(optionsTab==1){
                // ── P2 Keyboard bindings (11 keys) ──
                DrawText("P2 Keys — click row, press new key",(int)(BCX-MeasureText("P2 Keys — click row, press new key",18)*0.5f),(int)(SH*0.5f-232),18,Color{220,200,100,255});
                DrawText("(Used when 2nd player uses keyboard)",(int)(BCX-MeasureText("(Used when 2nd player uses keyboard)",14)*0.5f),(int)(SH*0.5f-208),14,Color{160,160,120,200});
                for(int i=0;i<11;i++){
                    float ky=SH*0.5f-190+i*44.0f;
                    drawKeyRow(i,BCX-320.0f,ky,40.0f,keyLabels[i],p2Keys.keys[i],rebindTargetP2);
                }
            } else {
                // ── Gamepad tab ──
                {
                    float sx=BCX-390,sy=SH*0.5f-220;
                    Color statCol=gpMenu?Color{50,200,80,255}:Color{180,60,60,255};
                    DrawCircle((int)(sx+8),(int)(sy+8),7,statCol);
                    DrawText(gpMenu?"Gamepad Detected":"No Gamepad Connected",(int)(sx+22),(int)(sy),18,statCol);
                }
                if(!gpMenu){
                    DrawText("Connect a gamepad to configure",(int)(BCX-MeasureText("Connect a gamepad to configure",18)*0.5f),(int)(SH*0.5f-80),18,Color{140,100,100,255});
                } else {
                    DrawText("P1 Gamepad — click row, press button (Water Girl moves need buttons 2-8)",(int)(BCX-MeasureText("P1 Gamepad — click row, press button (Water Girl moves need buttons 2-8)",18)*0.5f),(int)(SH*0.5f-240),18,Color{220,200,100,255});
                    for(int i=0;i<9;i++){
                        float gy=SH*0.5f-210+i*48.0f;
                        float gx=BCX-320;
                        bool active=(gpRebindTarget==i);
                        Color bc=active?Color{255,220,100,40}:Color{0,0,0,80};
                        Color lc=active?Color{255,220,100,255}:LIGHTGRAY;
                        DrawRectangle((int)gx,(int)(gy-4),640,42,bc);
                        DrawRectangleLinesEx({gx,gy-4,640,42},1,active?Color{255,220,100,200}:Color{100,100,100,100});
                        DrawText(gpLabels[i],(int)gx+8,(int)gy,16,lc);
                        const char* bname=active?"Press a button...":GamepadBtnName(p1Gamepad.buttons[i]);
                        DrawText(bname,(int)(gx+640-MeasureText(bname,16)-8),(int)gy,16,active?Color{255,220,100,255}:Color{100,220,255,255});
                        Rectangle btn={gx,gy-4,640,42};
                        if(!active&&CheckCollisionPointRec(GetMousePosition(),btn)&&IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) gpRebindTarget=i;
                    }
                }
            }
            // ── Frame Debug toggle ──────────────────────────────
            {
                float fdY=SH*0.5f+270,fdX=BCX-380;
                DrawLine((int)(BCX-400),(int)(fdY-14),(int)(BCX+400),(int)(fdY-14),Color{80,80,80,120});
                Rectangle fdBox={fdX,fdY,24,24};
                bool fdHov=CheckCollisionPointRec(GetMousePosition(),fdBox);
                DrawRectangleLinesEx(fdBox,2,fdHov?Color{255,220,100,255}:Color{180,180,180,160});
                if(frameDebugMode) DrawRectangle((int)fdX+4,(int)fdY+4,16,16,Color{50,200,80,255});
                DrawText("Frame Debug",(int)(fdX+34),(int)(fdY+3),20,frameDebugMode?Color{50,220,80,255}:LIGHTGRAY);
                DrawText(frameDebugMode?"ON — slow motion, frame counters, normalized sprite sizes":"OFF",(int)(fdX+34+MeasureText("Frame Debug",20)+12),(int)(fdY+3),16,frameDebugMode?Color{255,220,100,255}:Color{120,120,120,200});
                if(fdHov&&IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) frameDebugMode=!frameDebugMode;
            }
            DrawText("Click a row to rebind  |  ESC = back",(int)(BCX-MeasureText("Click a row to rebind  |  ESC = back",16)*0.5f),(int)(SH*0.5f+306),16,{120,120,120,180});
            EndDrawing();continue;
        }

        // ════════════════ PAUSED ═══════════════════════════════
        if(appState==GAME_PAUSED){
            pauseToggleCooldown-=dt;
            bool gpMenu=IsGamepadAvailable(0);
            bool navDown=IsKeyPressed(KEY_DOWN)||IsKeyPressed(KEY_S)||(gpMenu&&IsGamepadButtonPressed(0,GAMEPAD_BUTTON_LEFT_FACE_DOWN));
            bool navUp  =IsKeyPressed(KEY_UP)  ||IsKeyPressed(KEY_W)||(gpMenu&&IsGamepadButtonPressed(0,GAMEPAD_BUTTON_LEFT_FACE_UP));
            bool navOk  =IsKeyPressed(KEY_ENTER)||IsKeyPressed(KEY_KP_ENTER)||(gpMenu&&IsGamepadButtonPressed(0,GAMEPAD_BUTTON_RIGHT_FACE_DOWN));
            if(navDown) menuCurSel=(menuCurSel+1)%4;
            if(navUp)   menuCurSel=(menuCurSel+3)%4;
            // ESC resumes (with cooldown to prevent rapid toggle)
            if(IsKeyPressed(KEY_ESCAPE)&&pauseToggleCooldown<=0){menuCurSel=0;appState=GAME_PLAYING;pauseToggleCooldown=0.3f;}

            BeginDrawing();ClearBackground({8,4,18,255});
            DrawRectangle(0,0,SW,SH,{0,0,0,170});
            // Panel
            float panW=340,panH=320,panX=BCX-panW*0.5f,panY=SH*0.5f-panH*0.5f-20;
            DrawRectangle((int)panX,(int)panY,(int)panW,(int)panH,{5,2,18,220});
            DrawRectangleLinesEx({panX,panY,panW,panH},2,{120,80,200,220});
            DrawText("PAUSED",(int)(BCX-MeasureText("PAUSED",40)*0.5f),(int)(panY+14),40,{255,220,100,255});

            float bW=280,bH=52,bx=BCX,by0=panY+78;
            if(DrawBtnHL("Resume",  bx,by0,       bW,bH,24,menuCurSel==0)||(navOk&&menuCurSel==0)){menuCurSel=0;appState=GAME_PLAYING;}
            if(DrawBtnHL("Options", bx,by0+bH+10, bW,bH,24,menuCurSel==1)||(navOk&&menuCurSel==1)){
                menuCurSel=0;rebindTarget=-1;gpRebindTarget=-1;optionsTab=0;optionsPrevState=GAME_PAUSED;appState=MENU_OPTIONS;}
            // Save
            {bool sv=(DrawBtnHL("Save Game",bx,by0+(bH+10)*2,bW,bH,24,menuCurSel==2)||(navOk&&menuCurSel==2));
            if(sv){
                SaveData sd{};sd.numPlayers=numPlayers;sd.camX=camX;
                for(int i=0;i<numPlayers;i++){sd.pCharType[i]=(int)players[i].charType;sd.pHp[i]=players[i].hp;sd.pX[i]=players[i].x;}
                for(int i=0;i<DN;i++){sd.dHp[i]=demons[i].hp;sd.dStateInt[i]=(int)demons[i].state;sd.dX[i]=demons[i].x;}
                for(int i=0;i<NBEN;i++){sd.nbeHp[i]=nbe[i].hp;sd.nbeDead[i]=(int)nbe[i].dead;sd.nbeX[i]=nbe[i].x;}
                WriteSave(sd);
                DrawText("Saved!",(int)(BCX-MeasureText("Saved!",18)*0.5f),(int)(panY+panH-18),18,{80,220,80,255});
            }}
            if(DrawBtnHL("Quit to Menu",bx,by0+(bH+10)*3,bW,bH,24,menuCurSel==3)||(navOk&&menuCurSel==3)){
                menuCurSel=0;musicFadingOut=false;fadeTimer=0;musicVol=1;SetMusicVolume(openingMusic,1);PlayMusicStream(openingMusic);appState=MENU_MAIN;}
            EndDrawing();continue;
        }

        // ════════════════ LEVEL COMPLETE ═══════════════════════
        if(appState==LEVEL_COMPLETE){
            levelCompleteTimer+=dt;
            if(IsKeyPressed(KEY_ENTER)||IsKeyPressed(KEY_KP_ENTER)){
                StopMusicStream(nextLevelMusic);
                // Main campaign: after level 1, spawn obelisk boss
                if(!moreLevelsMode && currentLevel==1){
                    appState=CUTSCENE_MONUMENT;
                    csL3ElFrame=0;csL3ElTimer=0;csL3ElBobTime=0;
                    csL3DialogLine=0;csL3DialogChar=0;csL3TypingTimer=0;csL3LineTimer=0;
                    PlayMusicStream(witchFinalTalk);
                    // Obelisk initialized after cutscene 2 completes
                } else if(moreLevelsMode){
                    // More Levels mode: advance to next level if available
                    currentLevel++;
                    if(currentLevel>3){currentLevel=3;}
                    if(currentLevel==2){
                        appState=GAME_PLAYING;
                        for(int i=0;i<numPlayers;i++) ResetPlayer(players[i],players[i].charType,300+i*400.0f);
                        ResetDemon(demons[0],900,-1);ResetDemon(demons[1],1500,1);ResetDemon(demons[2],2200,-1);
                        ResetNBE(nbe[0],1200,1);ResetNBE(nbe[1],2000,-1);
                        demons[0].state=DS_DEAD;demons[1].state=DS_DEAD;demons[2].state=DS_DEAD;nbe[0].dead=true;nbe[1].dead=true;
                        camX=0;PlayMusicStream(openingMusic);musicVol=1.0f;SetMusicVolume(openingMusic,1.0f);
                    } else if(currentLevel==3){
                        appState=GAME_PLAYING;
                        for(int i=0;i<numPlayers;i++) ResetPlayer(players[i],players[i].charType,300+i*400.0f);
                        ResetDemon(demons[0],900,-1);ResetDemon(demons[1],1500,1);ResetDemon(demons[2],2200,-1);
                        ResetNBE(nbe[0],1200,1);ResetNBE(nbe[1],2000,-1);
                        demons[0].state=DS_DEAD;demons[1].state=DS_DEAD;demons[2].state=DS_DEAD;nbe[0].dead=true;nbe[1].dead=true;
                        camX=0;PlayMusicStream(openingMusic);musicVol=1.0f;SetMusicVolume(openingMusic,1.0f);
                    }
                }
            }
            if(IsKeyPressed(KEY_R)){
                // Retry same level
                StopMusicStream(nextLevelMusic);
                appState=GAME_PLAYING;
                for(int i=0;i<numPlayers;i++) ResetPlayer(players[i],players[i].charType,300+i*400.0f);
                ResetDemon(demons[0],900,-1);ResetDemon(demons[1],1500,1);ResetDemon(demons[2],2200,-1);
                ResetNBE(nbe[0],1200,1);ResetNBE(nbe[1],2000,-1);
                if(currentLevel==1){demons[2].state=DS_DEAD;nbe[1].dead=true;}
                if(currentLevel==2){demons[0].state=DS_DEAD;demons[1].state=DS_DEAD;demons[2].state=DS_DEAD;nbe[0].dead=true;nbe[1].dead=true;}
                camX=0;PlayMusicStream(openingMusic);musicVol=1.0f;SetMusicVolume(openingMusic,1.0f);
            }
            if(IsKeyPressed(KEY_ESCAPE)||IsKeyPressed(KEY_M)){appState=MENU_MAIN;}

            BeginDrawing();ClearBackground({8,4,18,255});
            DrawRectangle(0,0,SW,SH,{0,0,0,220});

            float fadeAlpha=clamp(levelCompleteTimer/LC_FADE_DUR,0.0f,1.0f);
            DrawText("LEVEL COMPLETE",(int)(BCX-MeasureText("LEVEL COMPLETE",48)*0.5f),(int)(SH*0.3f),48,{0,255,100,(unsigned char)(255*fadeAlpha)});

            float btn1x=BCX-180,btn2x=BCX+180,btny=SH*0.6f;
            if(DrawBtn("NEXT LEVEL",btn1x,btny,160,60,28)){
                StopMusicStream(nextLevelMusic);
                // Main campaign: after level 1, spawn obelisk boss
                if(!moreLevelsMode && currentLevel==1){
                    appState=CUTSCENE_MONUMENT;
                    csL3ElFrame=0;csL3ElTimer=0;csL3ElBobTime=0;
                    csL3DialogLine=0;csL3DialogChar=0;csL3TypingTimer=0;csL3LineTimer=0;
                    PlayMusicStream(witchFinalTalk);
                    // Obelisk initialized after cutscene 2 completes
                } else if(moreLevelsMode){
                    // More Levels mode: advance to next level if available
                    currentLevel++;
                    if(currentLevel>3){currentLevel=3;}
                    if(currentLevel==2){
                        appState=GAME_PLAYING;
                        for(int i=0;i<numPlayers;i++) ResetPlayer(players[i],players[i].charType,300+i*400.0f);
                        ResetDemon(demons[0],900,-1);ResetDemon(demons[1],1500,1);ResetDemon(demons[2],2200,-1);
                        ResetNBE(nbe[0],1200,1);ResetNBE(nbe[1],2000,-1);
                        demons[0].state=DS_DEAD;demons[1].state=DS_DEAD;demons[2].state=DS_DEAD;nbe[0].dead=true;nbe[1].dead=true;
                        camX=0;PlayMusicStream(openingMusic);musicVol=1.0f;SetMusicVolume(openingMusic,1.0f);
                    } else if(currentLevel==3){
                        appState=GAME_PLAYING;
                        for(int i=0;i<numPlayers;i++) ResetPlayer(players[i],players[i].charType,300+i*400.0f);
                        ResetDemon(demons[0],900,-1);ResetDemon(demons[1],1500,1);ResetDemon(demons[2],2200,-1);
                        ResetNBE(nbe[0],1200,1);ResetNBE(nbe[1],2000,-1);
                        demons[0].state=DS_DEAD;demons[1].state=DS_DEAD;demons[2].state=DS_DEAD;nbe[0].dead=true;nbe[1].dead=true;
                        camX=0;PlayMusicStream(openingMusic);musicVol=1.0f;SetMusicVolume(openingMusic,1.0f);
                    }
                }
            }
            if(DrawBtn("RETRY LEVEL",btn2x,btny,160,60,28)){
                StopMusicStream(nextLevelMusic);
                appState=GAME_PLAYING;
                for(int i=0;i<numPlayers;i++) ResetPlayer(players[i],players[i].charType,300+i*400.0f);
                ResetDemon(demons[0],900,-1);ResetDemon(demons[1],1500,1);ResetDemon(demons[2],2200,-1);
                ResetNBE(nbe[0],1200,1);ResetNBE(nbe[1],2000,-1);
                if(currentLevel==1){demons[2].state=DS_DEAD;nbe[1].dead=true;}
                if(currentLevel==2){demons[0].state=DS_DEAD;demons[1].state=DS_DEAD;demons[2].state=DS_DEAD;nbe[0].dead=true;nbe[1].dead=true;}
                camX=0;PlayMusicStream(openingMusic);musicVol=1.0f;SetMusicVolume(openingMusic,1.0f);
            }
            DrawText("Press ENTER for Next Level or R for Retry",(int)(BCX-MeasureText("Press ENTER for Next Level or R for Retry",16)*0.5f),(int)(SH*0.85f),16,{180,180,180,200});

            EndDrawing();continue;
        }

        // ════════════════ GAME OVER ════════════════════════════
        if(appState==GAME_OVER){
            if(IsKeyPressed(KEY_R)){
                for(int i=0;i<numPlayers;i++) ResetPlayer(players[i],players[i].charType,300+i*400.0f);
                ResetDemon(demons[0],900,-1);ResetDemon(demons[1],1500,1);ResetDemon(demons[2],2200,-1);
                ResetNBE(nbe[0],1200,1);ResetNBE(nbe[1],2000,-1);camX=0;appState=GAME_PLAYING;
            }
            if(IsKeyPressed(KEY_M)){musicFadingOut=false;fadeTimer=0;musicVol=1;SetMusicVolume(openingMusic,1);PlayMusicStream(openingMusic);appState=MENU_MAIN;}
            BeginDrawing();ClearBackground({8,4,18,255});
            DrawText("YOU DIED",SW/2-200,SH/2-80,96,RED);
            DrawText("R  Restart",SW/2-200,SH/2+20,36,LIGHTGRAY);
            DrawText("M  Main Menu",SW/2-200,SH/2+70,36,{180,180,180,200});
            EndDrawing();continue;
        }

        // ════════════════ GAME WIN ═════════════════════════════
        if(appState==GAME_WIN){
            if(IsKeyPressed(KEY_ENTER)||IsKeyPressed(KEY_KP_ENTER)||IsKeyPressed(KEY_M)){
                currentLevel=1;appState=MENU_MAIN;menuCurSel=0;
                StopMusicStream(witchDeathTalk);
                musicFadingOut=false;fadeTimer=0;musicVol=1;SetMusicVolume(openingMusic,1);PlayMusicStream(openingMusic);
            }
            BeginDrawing();ClearBackground({8,4,18,255});
            // Congratulations message with pulsing animation
            float pulse=1.0f+0.1f*sinf(GetTime()*2.0f);
            int pulseAlpha=(int)(200*pulse);
            DrawText("Congratulations!",(int)(BCX-MeasureText("Congratulations!",56)*0.5f),(int)(SH*0.3f),56,{255,220,100,(unsigned char)pulseAlpha});
            DrawText("You have saved the World!",(int)(BCX-MeasureText("You have saved the World!",32)*0.5f),(int)(SH*0.5f),32,{100,255,150,255});
            DrawText("Press ENTER to continue",(int)(BCX-MeasureText("Press ENTER to continue",20)*0.5f),(int)(SH*0.8f),20,{180,180,180,200});
            EndDrawing();continue;
        }

        // ════════════════ CUTSCENE INTRO ══════════════════════
        if(appState==CUTSCENE_INTRO){
            // Skip with Q
            if(IsKeyPressed(KEY_Q)){StopMusicStream(witchTalk);witchTalkActive=false;appState=GAME_PLAYING;continue;}
            // Eleonore animation
            csElTimer+=dt; if(csElTimer>=0.12f){csElTimer-=0.12f;csElFrame=(csElFrame+1)%EL_IDLE_F;}
            csElBobTime+=dt;

            // Typing animation — reveal chars at 35ms each
            const int lineLen=(csDialogLine<CS_LINE_COUNT)?(int)strlen(csLines[csDialogLine]):0;
            if(csDialogLine<CS_LINE_COUNT&&csDialogChar<lineLen){
                csTypingTimer+=dt;
                while(csTypingTimer>=0.035f&&csDialogChar<lineLen){csTypingTimer-=0.035f;csDialogChar++;}
            }

            // Auto-advance based on audio timing; reveal full text immediately at line start
            if(csDialogLine<CS_LINE_COUNT){
                csLineTimer+=dt;
                // Ensure full text is shown before advancing (wait at least until typing done)
                float holdAfter=0.4f; // brief pause after typing before advancing
                float timeToShow=(float)lineLen*0.035f+holdAfter;
                float advanceAt=(csLineDurations[csDialogLine]>timeToShow)?csLineDurations[csDialogLine]:timeToShow;
                if(csLineTimer>=advanceAt){
                    csDialogLine++;csDialogChar=0;csTypingTimer=0;csLineTimer=0;
                    if(csDialogLine>=CS_LINE_COUNT){
                        StopMusicStream(witchTalk);witchTalkActive=false;
                        appState=GAME_PLAYING;
                        goto cutscene_done;
                    }
                }
            }

            // ── DRAW ──────────────────────────────────────────
            {
            BeginDrawing(); ClearBackground({10,5,20,255});
            for(int i=0;i<NL;i++) DrawBg(bgTex[i],0,bgPar[i]);

            const float EL_SC=4.0f;
            const float EL_W=64*EL_SC, EL_H=64*EL_SC;
            const float SH_SC=4.0f;
            const float SH_W=32*SH_SC, SH_H=32*SH_SC;
            const float EL_CX=1480.0f; // Eleonore center X on screen

            // Floating bob
            float elY=GROUND_Y-EL_H-55.0f+sinf(csElBobTime*1.6f)*14.0f;
            float elX=EL_CX-EL_W*0.5f;

            // Shadow at ground level (below Eleonore, centered)
            float shX=EL_CX-SH_W*0.5f;
            float shY=GROUND_Y-SH_H*0.5f+8.0f;
            // shadow alpha pulses gently with the bob
            unsigned char shA=(unsigned char)(160+40*sinf(csElBobTime*1.6f));
            DrawTexturePro(elShadow[csElFrame],{0,0,32,32},{shX,shY,SH_W,SH_H},{0,0},0,{255,255,255,shA});

            // Player characters (idle) on left side — camX=0 so world==screen
            for(int pi=0;pi<numPlayers;pi++){
                Player& p=players[pi];
                float ph=p.dH(), pw=p.dW();
                float px2=(numPlayers==1)?200.0f:100.0f+pi*320.0f;
                float py2=GROUND_Y-ph;
                if(p.charType==CHAR_ICE){
                    DrawTexturePro(lyraSheet,{(float)(cpI*LFW),(float)(ROW_IDLE*LFH),(float)LFW,(float)LFH},{px2,py2,pw,ph},{0,0},0,WHITE);
                }else if(p.charType==CHAR_WATER){
                    DrawTexturePro(waterSheet,{(float)(cpW*WFW),(float)(WA[WA_IDLE].row*WFH),(float)WFW,(float)WFH},{px2,py2,pw,ph},{0,0},0,WHITE);
                }else if(p.charType==CHAR_NIGHTBORNE){
                    const NBAnimDef& d=NBA[NB_IDLE];
                    DrawTexturePro(nbSheet,{(float)((d.col+cpNB)*NBFW),(float)(d.row*NBFH),(float)NBFW,(float)NBFH},{px2,py2,pw,ph},{0,0},0,WHITE);
                }
            }

            // Eleonore — flipped to face left (negative srcW)
            DrawTexturePro(elIdle[csElFrame],{64,0,-64,64},{elX,elY,EL_W,EL_H},{0,0},0,WHITE);

            // ── Dialogue box ──────────────────────────────────
            const float BOX_H=185.0f, BOX_Y=(float)SH-BOX_H;
            DrawRectangle(0,(int)BOX_Y,SW,(int)BOX_H,{4,1,14,225});
            DrawRectangleLinesEx({0,BOX_Y,(float)SW,BOX_H},2,{130,50,200,220});
            // Gradient top line
            DrawRectangle(0,(int)BOX_Y,SW,3,{160,60,240,160});

            // Speaker name
            const char* spkr="Eleonore";
            DrawText(spkr,44,(int)(BOX_Y+16),30,{180,80,255,255});
            int spkrW=MeasureText(spkr,30);
            DrawLine(44,(int)(BOX_Y+50),44+spkrW+40,(int)(BOX_Y+50),{140,60,200,180});

            // Typing text
            if(csDialogLine<CS_LINE_COUNT){
                char partial[256]={0};
                int show=csDialogChar<lineLen?csDialogChar:lineLen;
                strncpy(partial,csLines[csDialogLine],show); partial[show]=0;
                DrawText(partial,44,(int)(BOX_Y+62),26,{240,230,255,255});

                // Blinking cursor while typing
                if(csDialogChar<lineLen){
                    int tw=MeasureText(partial,26);
                    if((int)(csElBobTime*4)%2==0)
                        DrawText("|",(int)(44+tw+2),(int)(BOX_Y+62),26,{180,80,255,200});
                }

                // Progress bar showing time remaining for current line
                if(csDialogLine<CS_LINE_COUNT&&csLineDurations[csDialogLine]>0){
                    float prog=csLineTimer/csLineDurations[csDialogLine];
                    if(prog>1.0f) prog=1.0f;
                    float barW=300.0f;
                    DrawRectangle((int)(SW-barW-30),(int)(BOX_Y+BOX_H-22),(int)barW,6,{40,20,60,180});
                    DrawRectangle((int)(SW-barW-30),(int)(BOX_Y+BOX_H-22),(int)(barW*prog),6,{160,80,240,220});
                }
            }
            EndDrawing();
            } // end draw block
            cutscene_done:;
            continue;
        }

        // ════════════════ CUTSCENE LEVEL 3 INTRO ════════════════
        if(appState==CUTSCENE_MONUMENT){
            // Skip with Q — mirrors cutscene completion: spawn obelisk + 2 demons
            if(IsKeyPressed(KEY_Q)){
                StopMusicStream(witchFinalTalk);
                appState=GAME_PLAYING;
                ResetDemon(demons[0],800,-1);ResetDemon(demons[1],1200,1);demons[2].state=DS_DEAD;
                for(int i=0;i<NBEN;i++) ResetNBE(nbe[i],0,-1);
                nbe[0].dead=true;nbe[1].dead=true;
                obelisk.x=WORLD_W*0.75f;obelisk.y=GROUND_Y;
                obelisk.hp=obelisk.maxHp=40;obelisk.destroyed=false;
                obelisk.clip.set(13,0.10f,true);obelisk.frame=0;
                obeliskActive=true;camX=0;
                PlayMusicStream(openingMusic);musicVol=1.0f;SetMusicVolume(openingMusic,1.0f);
                continue;
            }
            UpdateMusicStream(witchFinalTalk);
            csL3ElTimer+=dt; if(csL3ElTimer>=0.12f){csL3ElTimer-=0.12f;csL3ElFrame=(csL3ElFrame+1)%EL_IDLE_F;}
            csL3ElBobTime+=dt;
            // Update obelisk animation (13 frames)
            obelisk.clip.tick(dt);
            if(obelisk.clip.done) obelisk.clip.frame=0;
            obelisk.frame=obelisk.clip.frame%13;
            const int lineLen=(csL3DialogLine<CS_L3_LINE_COUNT)?(int)strlen(csL3Lines[csL3DialogLine]):0;
            if(csL3DialogLine<CS_L3_LINE_COUNT&&csL3DialogChar<lineLen){
                csL3TypingTimer+=dt;
                while(csL3TypingTimer>=0.035f&&csL3DialogChar<lineLen){csL3TypingTimer-=0.035f;csL3DialogChar++;}
            }
            if(csL3DialogLine<CS_L3_LINE_COUNT){
                csL3LineTimer+=dt;
                float timeToShow=lineLen*0.035f+0.4f;
                float advanceAt=clamp(csL3LineDurations[csL3DialogLine],timeToShow,20.0f);
                if(csL3LineTimer>=advanceAt){
                    csL3DialogLine++;csL3DialogChar=0;csL3TypingTimer=0;csL3LineTimer=0;
                }
                if(csL3DialogLine>=CS_L3_LINE_COUNT){
                    StopMusicStream(witchFinalTalk);
                    appState=GAME_PLAYING;
                    // Spawn 2 enemies with obelisk on right side
                    ResetDemon(demons[0],800,-1);
                    ResetDemon(demons[1],1200,1);
                    demons[2].state=DS_DEAD;  // Only 2 demons
                    for(int i=0;i<NBEN;i++) ResetNBE(nbe[i],0,-1);
                    nbe[0].dead=true;nbe[1].dead=true;  // No nightbornes
                    // Initialize obelisk on RIGHT SIDE with low HP (2-3 hits)
                    obelisk.x=WORLD_W*0.75f;
                    obelisk.y=GROUND_Y;
                    obelisk.hp=obelisk.maxHp=40;
                    obelisk.destroyed=false;
                    obelisk.clip.set(13,0.10f,true);  // 13 frames, idle animation
                    obelisk.frame=0;
                    obeliskActive=true;  // Show obelisk in gameplay
                    camX=0;
                    PlayMusicStream(openingMusic);musicVol=1.0f;SetMusicVolume(openingMusic,1.0f);
                }
            }
            {
            BeginDrawing();ClearBackground({68,82,108,255});
            for(int i=0;i<NL;i++) DrawBg(bgTex[i],0,bgPar[i]);
            // Draw animated obelisk BEHIND witch (right side, background) - 13 frames in one row
            float stoneW=100, stoneH=125;
            int frameX=obelisk.frame*ObeliskBoss::FRAME_W;  // All frames in one row
            DrawTexturePro(obelisk.sprite,{(float)frameX,0,(float)ObeliskBoss::FRAME_W,(float)ObeliskBoss::FRAME_H},
                {SW*0.6f-stoneW*0.5f,GROUND_Y-stoneH*0.5f,stoneW,stoneH},{0,0},0,WHITE);  // Right side, ground level
            // Draw Eleonore on RIGHT side
            float EL_CX_R=1400.0f,EL_W=256,EL_H=256;
            float elX_R=EL_CX_R-EL_W*0.5f;
            float elY_R=GROUND_Y-EL_H-55.0f+sinf(csL3ElBobTime*1.6f)*14.0f;
            DrawTexturePro(elIdle[csL3ElFrame],{64,0,-64,64},{elX_R,elY_R,EL_W,EL_H},{0,0},0,WHITE);
            float shW=128,shH=128;
            float shA=160+40*sinf(csL3ElBobTime*1.6f);
            DrawTexturePro(elShadow[csL3ElFrame],{16,0,-16,16},{EL_CX_R-shW*0.5f,GROUND_Y-shH+8,shW,shH},{0,0},0,{255,255,255,(unsigned char)shA});
            // Draw dialogue box
            float BOX_H=185.0f,BOX_Y=SH-BOX_H;
            DrawRectangle(0,(int)BOX_Y,SW,(int)BOX_H,{4,1,14,225});
            DrawRectangleLinesEx({0,BOX_Y,(float)SW,BOX_H},2,{130,50,200,220});
            DrawRectangle(0,(int)BOX_Y,SW,3,{160,60,240,160});
            DrawText("Eleonore",44,(int)(BOX_Y+16),30,{180,80,255,255});
            if(csL3DialogLine<CS_L3_LINE_COUNT){
                char partial[512]={0};
                int show=csL3DialogChar<lineLen?csL3DialogChar:lineLen;
                strncpy(partial,csL3Lines[csL3DialogLine],show);partial[show]=0;
                DrawText(partial,44,(int)(BOX_Y+62),26,{240,230,255,255});
                if(csL3DialogChar<lineLen&&(int)(csL3ElBobTime*4)%2==0) DrawText("|",(int)(44+MeasureText(partial,26)),int(BOX_Y+62),26,{240,230,255,255});
            }
            float progW=300,progX=SW-330,progY=BOX_Y+163;
            float progress=csL3LineTimer/csL3LineDurations[csL3DialogLine>0?csL3DialogLine:0];progress=clamp(progress,0.0f,1.0f);
            DrawRectangle((int)progX,(int)progY,(int)progW,6,{30,30,30,180});
            DrawRectangle((int)progX,(int)progY,(int)(progW*progress),6,{150,200,255,200});
            EndDrawing();
            }
            continue;
        }

        // ════════════════ CUTSCENE FINAL VICTORY ═════════════════
        if(appState==CUTSCENE_FINAL_VICTORY){
            // Skip with Q
            if(IsKeyPressed(KEY_Q)){StopMusicStream(witchDeathTalk);appState=GAME_WIN;continue;}
            UpdateMusicStream(witchDeathTalk);
            vicFadeTimer+=dt;
            csVicElTimer+=dt; if(csVicElTimer>=0.12f){csVicElTimer-=0.12f;csVicElFrame=(csVicElFrame+1)%EL_IDLE_F;}
            csVicElBobTime+=dt;
            const int vicLineLen=(csVicDialogLine<CS_VIC_LINE_COUNT)?(int)strlen(csVicLines[csVicDialogLine]):0;
            if(csVicDialogLine<CS_VIC_LINE_COUNT&&csVicDialogChar<vicLineLen){
                csVicTypingTimer+=dt;
                while(csVicTypingTimer>=0.035f&&csVicDialogChar<vicLineLen){csVicTypingTimer-=0.035f;csVicDialogChar++;}
            }
            if(csVicDialogLine<CS_VIC_LINE_COUNT){
                csVicLineTimer+=dt;
                float timeToShow=vicLineLen*0.035f+0.4f;
                float advanceAt=clamp(csVicLineDurations[csVicDialogLine],timeToShow,20.0f);
                if(csVicLineTimer>=advanceAt){
                    csVicDialogLine++;csVicDialogChar=0;csVicTypingTimer=0;csVicLineTimer=0;
                }
                if(csVicDialogLine>=CS_VIC_LINE_COUNT){
                    StopMusicStream(witchDeathTalk);
                    appState=GAME_WIN;
                }
            }
            {
            BeginDrawing();ClearBackground({68,82,108,255});
            // Fade effect
            float fadeIn=clamp(vicFadeTimer/1.0f,0.0f,1.0f);
            unsigned char fadeAlpha=(unsigned char)(255*fadeIn);
            for(int i=0;i<NL;i++) DrawBg(bgTex[i],0,bgPar[i]);
            // Draw Eleonore CENTERED
            float EL_CX=960,EL_W_V=280,EL_H_V=280;
            float elX_V=EL_CX-EL_W_V*0.5f;
            float elY_V=GROUND_Y-EL_H_V-55.0f+sinf(csVicElBobTime*1.6f)*14.0f;
            DrawTexturePro(elIdle[csVicElFrame],{64,0,-64,64},{elX_V,elY_V,EL_W_V,EL_H_V},{0,0},0,{255,255,255,fadeAlpha});
            float shW_V=140,shH_V=140;
            float shA_V=160+40*sinf(csVicElBobTime*1.6f);
            DrawTexturePro(elShadow[csVicElFrame],{16,0,-16,16},{EL_CX-shW_V*0.5f,GROUND_Y-shH_V+8,shW_V,shH_V},{0,0},0,{255,255,255,(unsigned char)(shA_V*fadeIn/255)});
            // Draw dialogue box
            float BOX_H_V=185.0f,BOX_Y_V=SH-BOX_H_V;
            DrawRectangle(0,(int)BOX_Y_V,SW,(int)BOX_H_V,{4,1,14,(unsigned char)(225*fadeIn)});
            DrawRectangleLinesEx({0,BOX_Y_V,(float)SW,BOX_H_V},2,{130,50,200,(unsigned char)(220*fadeIn)});
            DrawText("Eleonore",44,(int)(BOX_Y_V+16),30,{180,80,255,fadeAlpha});
            if(csVicDialogLine<CS_VIC_LINE_COUNT){
                char partial[512]={0};
                int show=csVicDialogChar<vicLineLen?csVicDialogChar:vicLineLen;
                strncpy(partial,csVicLines[csVicDialogLine],show);partial[show]=0;
                DrawText(partial,44,(int)(BOX_Y_V+62),26,{240,230,255,fadeAlpha});
                if(csVicDialogChar<vicLineLen&&(int)(csVicElBobTime*4)%2==0) DrawText("|",(int)(44+MeasureText(partial,26)),int(BOX_Y_V+62),26,{240,230,255,fadeAlpha});
            }
            EndDrawing();
            }
            continue;
        }

        // ════════════════ GAME PLAYING ═════════════════════════
        if(appState==GAME_PLAYING){
        pauseToggleCooldown-=dt;
        if(IsKeyPressed(KEY_ESCAPE)&&pauseToggleCooldown<=0){menuCurSel=0;appState=GAME_PAUSED;pauseToggleCooldown=0.3f;continue;}

        // Debug: Toggle Nightborne Idle frame analysis (press D)
        if(IsKeyPressed(KEY_D)) debugNBIdle=!debugNBIdle;
        // Debug: Toggle detailed frame/timer logging (press G)
        if(IsKeyPressed(KEY_G)) debugAnimDetail=!debugAnimDetail;

        float dt2=dt;
        if(frameDebugMode) dt2*=FRAME_DEBUG_SLOW;

        // Convenience key helpers (P1 configurable)
        auto KD=[&](int i)->bool{return IsKeyDown(p1Keys.keys[i]);};
        auto KP=[&](int i)->bool{return IsKeyPressed(p1Keys.keys[i]);};
        // indices: 0=moveL 1=moveR 2=jump 3=melee 4=ranged 5=dash 6=sk1 7=sk2 8=sk3 9=aoe

        // Update AOE timers for all players
        for(int pi=0;pi<numPlayers;pi++){
            Player& p=players[pi];
            if(p.aoeActive){p.aoeTimer-=dt2;if(p.aoeTimer<=0) p.aoeActive=false;}
            if(p.iframes>0) p.iframes-=dt2;
        }

        // ── Water Heal Update ──────────────────────────────────
        if(healActive){
            healTimer+=dt2;
            if(healTimer>=HEAL_ANIM_DURATION){
                healActive=false;
                healTimer=0.0f;
                healingPlayerIdx=-1;
            }
        }

        // ── P1 INPUT ──────────────────────────────────────────
        if(p1InputMethod==0){
            // Keyboard input
            Player& p=players[0];
            switch(p.charType){
            case CHAR_ICE:
                if(!p.locked){
                    if(KP(3)){p.setAnim(LA_MELEE, true);PlaySound(sndMelee);}
                    else if(KP(4)){p.setAnim(LA_RANGED,true);PlaySound(sndRanged);}
                    else if(KP(5)){p.setAnim(LA_DASH,  true);PlaySound(sndDash);}
                }
                {float mvx=0;
                if(!p.locked){if(KD(0)){mvx=-WALK_SPD;p.left=true;}if(KD(1)){mvx=WALK_SPD;p.left=false;}}
                else if(p.anim==LA_DASH) mvx=p.left?-DASH_SPD:DASH_SPD;
                if(p.ground&&!p.locked&&KP(2)) p.vy=JUMP_VEL;
                p.vx=mvx;p.vy+=GRAVITY*dt2;p.x+=p.vx*dt2;p.y+=p.vy*dt2;
                float gT=GROUND_Y-p.dH();if(p.y>=gT){p.y=gT;p.vy=0;p.ground=true;}else p.ground=false;
                p.x=clamp(p.x,0.0f,(float)WORLD_W-p.dW());
                if(!p.locked) p.setAnim(mvx?LA_RUN:LA_IDLE);
                p.clip.tick(dt2);if(p.clip.done&&p.locked) p.setAnim(LA_IDLE,true);}
                break;
            case CHAR_WATER:
                if(!p.locked){
                    if     (KP(3)){p.setWAnim(WA_ATK1,   true);PlayCharacterVoice(p.charType,0);}
                    else if(KP(4)){p.setWAnim(WA_ATK2,   true);PlayCharacterVoice(p.charType,0);}
                    else if(KP(5)){p.setWAnim(WA_SURF,   true);PlaySound(sndDash);}
                    else if(KP(6)){p.setWAnim(WA_ATK3,   true);PlayCharacterVoice(p.charType,0);}
                    else if(KP(7)){p.setWAnim(WA_AIR_ATK,true);PlayCharacterVoice(p.charType,0);}
                    else if(KP(8)){p.setWAnim(WA_HEAL,   true);PlayCharacterVoice(p.charType,0);
                        if(!healActive){
                            healActive=true;healTimer=0.0f;healingPlayerIdx=0;
                            // Heal all players to 90%
                            for(int hi=0;hi<numPlayers;hi++){players[hi].hp=HEAL_TARGET_HP;}
                        }
                    }
                    else if(KP(9)){
                        p.setWAnim(WA_SP_ATK,true);PlayCharacterVoice(p.charType,0);
                        // Set AOE data for damage (no visual effect)
                        p.aoeActive=true;p.aoeTimer=WA[WA_SP_ATK].frames*WA[WA_SP_ATK].spd;p.aoeDur=p.aoeTimer;
                        p.aoeX=p.cx();p.aoeY=p.cy();p.aoeR=280;p.aoeLeft=p.left;
                    }
                }
                {float mvx=0;
                if(!p.locked){if(KD(0)){mvx=-WALK_SPD;p.left=true;}if(KD(1)){mvx=WALK_SPD;p.left=false;}}
                else if(p.wanim==WA_SURF) mvx=p.left?-DASH_SPD:DASH_SPD;
                if(p.ground&&!p.locked&&KP(2)){p.vy=JUMP_VEL;p.setWAnim(WA_JUMP_UP,true);}
                p.vx=mvx;p.vy+=GRAVITY*dt2;p.x+=p.vx*dt2;p.y+=p.vy*dt2;
                float gT=GROUND_Y-p.dH();if(p.y>=gT){p.y=gT;p.vy=0;p.ground=true;}else p.ground=false;
                p.x=clamp(p.x,0.0f,(float)WORLD_W-p.dW());
                if(!p.locked){if(!p.ground) p.setWAnim(p.vy>0?WA_JUMP_DOWN:WA_JUMP_UP);else p.setWAnim(mvx?WA_WALK:WA_IDLE);}
                p.clip.tick(dt2);if(p.clip.done&&p.locked){p.locked=false;p.attacking=false;p.setWAnim(p.ground?WA_IDLE:WA_JUMP_DOWN,true);}}
                break;
            default: // NIGHTBORNE
                if(!p.locked){
                    if     (KP(3)){p.setNBAnim(NB_ATTACK,true);PlayCharacterVoice(p.charType,0);}
                    else if(KP(4)){p.setNBAnim(NB_ATTACK,true);PlayCharacterVoice(p.charType,0);}
                    else if(KP(5)){p.setNBAnim(NB_ATTACK,true);PlaySound(sndDash);}
                }
                {float mvx=0;
                if(!p.locked){if(KD(0)){mvx=-WALK_SPD;p.left=true;}if(KD(1)){mvx=WALK_SPD;p.left=false;}}
                if(p.ground&&!p.locked&&KP(2)) p.vy=JUMP_VEL;
                p.vx=mvx;p.vy+=GRAVITY*dt2;p.x+=p.vx*dt2;p.y+=p.vy*dt2;
                float gT=GROUND_Y-p.dH();if(p.y>=gT){p.y=gT;p.vy=0;p.ground=true;}else p.ground=false;
                p.x=clamp(p.x,0.0f,(float)WORLD_W-p.dW());
                if(!p.locked) p.setNBAnim(mvx?NB_RUN:NB_IDLE);
                p.clip.tick(dt2);if(p.clip.done&&p.locked){p.locked=false;p.attacking=false;p.setNBAnim(NB_IDLE,true);}}
                break;
            }
        } else {
            // Gamepad input (p1InputMethod==1)
            Player& p=players[0];
            bool gpOk=IsGamepadAvailable(0);
            float ax=gpOk?GetGamepadAxisMovement(0,GAMEPAD_AXIS_LEFT_X):0;
            bool gL=ax<-0.3f||(gpOk&&IsGamepadButtonDown(0,GAMEPAD_BUTTON_LEFT_FACE_LEFT));
            bool gR=ax>0.3f||(gpOk&&IsGamepadButtonDown(0,GAMEPAD_BUTTON_LEFT_FACE_RIGHT));
            bool gJump=gpOk&&IsGamepadButtonPressed(0,p1Gamepad.buttons[1]); // Jump
            bool gMelee=gpOk&&IsGamepadButtonPressed(0,p1Gamepad.buttons[2]); // Melee (X)
            bool gRanged=gpOk&&IsGamepadButtonPressed(0,p1Gamepad.buttons[3]); // Ranged (B)
            bool gDash=gpOk&&IsGamepadButtonPressed(0,p1Gamepad.buttons[4]); // Dash (Y)
            bool gATK3=gpOk&&IsGamepadButtonPressed(0,p1Gamepad.buttons[5]); // ATK3 (RB) - water girl
            bool gAirAtk=gpOk&&IsGamepadButtonPressed(0,p1Gamepad.buttons[6]); // Air Attack (LT) - water girl
            bool gHeal=gpOk&&IsGamepadButtonPressed(0,p1Gamepad.buttons[7]); // Heal (LB) - water girl
            bool gSPAtk=gpOk&&IsGamepadButtonPressed(0,p1Gamepad.buttons[8]); // Special Attack (RT) - water girl
            switch(p.charType){
            case CHAR_ICE:
                if(!p.locked){
                    if(gMelee){p.setAnim(LA_MELEE, true);PlaySound(sndMelee);}
                    else if(gRanged){p.setAnim(LA_RANGED,true);PlaySound(sndRanged);}
                    else if(gDash){p.setAnim(LA_DASH,  true);PlaySound(sndDash);}
                }
                {float mvx=0;
                if(!p.locked){if(gL){mvx=-WALK_SPD;p.left=true;}if(gR){mvx=WALK_SPD;p.left=false;}}
                else if(p.anim==LA_DASH) mvx=p.left?-DASH_SPD:DASH_SPD;
                if(p.ground&&!p.locked&&gJump) p.vy=JUMP_VEL;
                p.vx=mvx;p.vy+=GRAVITY*dt2;p.x+=p.vx*dt2;p.y+=p.vy*dt2;
                float gT=GROUND_Y-p.dH();if(p.y>=gT){p.y=gT;p.vy=0;p.ground=true;}else p.ground=false;
                p.x=clamp(p.x,0.0f,(float)WORLD_W-p.dW());
                if(!p.locked) p.setAnim(mvx?LA_RUN:LA_IDLE);
                p.clip.tick(dt2);if(p.clip.done&&p.locked) p.setAnim(LA_IDLE,true);}
                break;
            case CHAR_WATER:
                if(!p.locked){
                    if(gMelee){p.setWAnim(WA_ATK1,   true);PlayCharacterVoice(p.charType,0);}
                    else if(gRanged){p.setWAnim(WA_ATK2,true);PlayCharacterVoice(p.charType,0);}
                    else if(gDash){p.setWAnim(WA_SURF,  true);PlaySound(sndDash);}
                    else if(gATK3){p.setWAnim(WA_ATK3,  true);PlayCharacterVoice(p.charType,0);}
                    else if(gAirAtk){p.setWAnim(WA_AIR_ATK,true);PlayCharacterVoice(p.charType,0);}
                    else if(gHeal){p.setWAnim(WA_HEAL,   true);PlayCharacterVoice(p.charType,0);
                        if(!healActive){
                            healActive=true;healTimer=0.0f;healingPlayerIdx=0;
                            for(int hi=0;hi<numPlayers;hi++){players[hi].hp=HEAL_TARGET_HP;}
                        }
                    }
                    else if(gSPAtk){
                        p.setWAnim(WA_SP_ATK,true);PlayCharacterVoice(p.charType,0);
                        p.aoeActive=true;p.aoeTimer=WA[WA_SP_ATK].frames*WA[WA_SP_ATK].spd;p.aoeDur=p.aoeTimer;
                        p.aoeX=p.cx();p.aoeY=p.cy();p.aoeR=280;p.aoeLeft=p.left;
                    }
                }
                {float mvx=0;
                if(!p.locked){if(gL){mvx=-WALK_SPD;p.left=true;}if(gR){mvx=WALK_SPD;p.left=false;}}
                else if(p.wanim==WA_SURF) mvx=p.left?-DASH_SPD:DASH_SPD;
                if(p.ground&&!p.locked&&gJump){p.vy=JUMP_VEL;p.setWAnim(WA_JUMP_UP,true);}
                p.vx=mvx;p.vy+=GRAVITY*dt2;p.x+=p.vx*dt2;p.y+=p.vy*dt2;
                float gT=GROUND_Y-p.dH();if(p.y>=gT){p.y=gT;p.vy=0;p.ground=true;}else p.ground=false;
                p.x=clamp(p.x,0.0f,(float)WORLD_W-p.dW());
                if(!p.locked){if(!p.ground) p.setWAnim(p.vy>0?WA_JUMP_DOWN:WA_JUMP_UP);else p.setWAnim(mvx?WA_WALK:WA_IDLE);}
                p.clip.tick(dt2);if(p.clip.done&&p.locked){p.locked=false;p.attacking=false;p.setWAnim(p.ground?WA_IDLE:WA_JUMP_DOWN,true);}}
                break;
            default: // NIGHTBORNE
                if(!p.locked){
                    if(gMelee){p.setNBAnim(NB_ATTACK,true);PlayCharacterVoice(p.charType,0);}
                    else if(gRanged){p.setNBAnim(NB_ATTACK,true);PlayCharacterVoice(p.charType,0);}
                    else if(gDash){p.setNBAnim(NB_ATTACK,true);PlaySound(sndDash);}
                }
                {float mvx=0;
                if(!p.locked){if(gL){mvx=-WALK_SPD;p.left=true;}if(gR){mvx=WALK_SPD;p.left=false;}}
                if(p.ground&&!p.locked&&gJump) p.vy=JUMP_VEL;
                p.vx=mvx;p.vy+=GRAVITY*dt2;p.x+=p.vx*dt2;p.y+=p.vy*dt2;
                float gT=GROUND_Y-p.dH();if(p.y>=gT){p.y=gT;p.vy=0;p.ground=true;}else p.ground=false;
                p.x=clamp(p.x,0.0f,(float)WORLD_W-p.dW());
                if(!p.locked) p.setNBAnim(mvx?NB_RUN:NB_IDLE);
                p.clip.tick(dt2);if(p.clip.done&&p.locked){p.locked=false;p.attacking=false;p.setNBAnim(NB_IDLE,true);}}
                break;
            }
        }

        // ── P2 INPUT (Gamepad only) ────────────────────────────
        if(numPlayers>=2){
            Player& p=players[1];
            bool pL,pR,pJump,pMelee,pRanged,pDash,pHeal,pAOE;

            // P2 uses gamepad only
            bool gpOk2=IsGamepadAvailable(1);  // P2 uses gamepad slot 1
            float ax2=gpOk2?GetGamepadAxisMovement(1,GAMEPAD_AXIS_LEFT_X):0;
            pL   =(ax2<-0.3f)||(gpOk2&&IsGamepadButtonDown(1,GAMEPAD_BUTTON_LEFT_FACE_LEFT));
            pR   =(ax2>0.3f) ||(gpOk2&&IsGamepadButtonDown(1,GAMEPAD_BUTTON_LEFT_FACE_RIGHT));
            pJump  =gpOk2&&IsGamepadButtonPressed(1,p2Gamepad.buttons[1]);
            pMelee =gpOk2&&IsGamepadButtonPressed(1,p2Gamepad.buttons[2]);
            pRanged=gpOk2&&IsGamepadButtonPressed(1,p2Gamepad.buttons[3]);
            pDash  =gpOk2&&IsGamepadButtonPressed(1,p2Gamepad.buttons[4]);
            pHeal  =gpOk2&&IsGamepadButtonPressed(1,p2Gamepad.buttons[6]);
            pAOE   =gpOk2&&IsGamepadButtonPressed(1,p2Gamepad.buttons[5]);

            switch(p.charType){
            case CHAR_ICE:
                if(!p.locked){
                    if(pMelee){p.setAnim(LA_MELEE, true);PlaySound(sndMelee);}
                    else if(pRanged){p.setAnim(LA_RANGED,true);PlaySound(sndRanged);}
                    else if(pDash){p.setAnim(LA_DASH,  true);PlaySound(sndDash);}
                }
                {float mvx=0;
                if(!p.locked){if(pL){mvx=-WALK_SPD;p.left=true;}if(pR){mvx=WALK_SPD;p.left=false;}}
                else if(p.anim==LA_DASH) mvx=p.left?-DASH_SPD:DASH_SPD;
                if(p.ground&&!p.locked&&pJump) p.vy=JUMP_VEL;
                p.vx=mvx;p.vy+=GRAVITY*dt2;p.x+=p.vx*dt2;p.y+=p.vy*dt2;
                float gT=GROUND_Y-p.dH();if(p.y>=gT){p.y=gT;p.vy=0;p.ground=true;}else p.ground=false;
                p.x=clamp(p.x,0.0f,(float)WORLD_W-p.dW());
                if(!p.locked) p.setAnim(mvx?LA_RUN:LA_IDLE);
                p.clip.tick(dt2);if(p.clip.done&&p.locked) p.setAnim(LA_IDLE,true);}
                break;
            case CHAR_WATER:
                if(!p.locked){
                    if(pMelee){p.setWAnim(WA_ATK1,   true);PlayCharacterVoice(p.charType,0);}
                    else if(pRanged){p.setWAnim(WA_ATK2,true);PlayCharacterVoice(p.charType,0);}
                    else if(pDash){p.setWAnim(WA_SURF,  true);PlaySound(sndDash);}
                    else if(pHeal){p.setWAnim(WA_HEAL,   true);PlayCharacterVoice(p.charType,0);
                        if(!healActive){
                            healActive=true;healTimer=0.0f;healingPlayerIdx=1;
                            // Heal all players to 90%
                            for(int hi=0;hi<numPlayers;hi++){players[hi].hp=HEAL_TARGET_HP;}
                        }
                    }
                    else if(pAOE){
                        p.setWAnim(WA_SP_ATK,true);PlayCharacterVoice(p.charType,0);
                        // Set AOE data for damage (no visual effect)
                        p.aoeActive=true;p.aoeTimer=WA[WA_SP_ATK].frames*WA[WA_SP_ATK].spd;p.aoeDur=p.aoeTimer;
                        p.aoeX=p.cx();p.aoeY=p.cy();p.aoeR=280;p.aoeLeft=p.left;
                    }
                }
                {float mvx=0;
                if(!p.locked){if(pL){mvx=-WALK_SPD;p.left=true;}if(pR){mvx=WALK_SPD;p.left=false;}}
                else if(p.wanim==WA_SURF) mvx=p.left?-DASH_SPD:DASH_SPD;
                if(p.ground&&!p.locked&&pJump){p.vy=JUMP_VEL;p.setWAnim(WA_JUMP_UP,true);}
                p.vx=mvx;p.vy+=GRAVITY*dt2;p.x+=p.vx*dt2;p.y+=p.vy*dt2;
                float gT=GROUND_Y-p.dH();if(p.y>=gT){p.y=gT;p.vy=0;p.ground=true;}else p.ground=false;
                p.x=clamp(p.x,0.0f,(float)WORLD_W-p.dW());
                if(!p.locked){if(!p.ground) p.setWAnim(p.vy>0?WA_JUMP_DOWN:WA_JUMP_UP);else p.setWAnim(mvx?WA_WALK:WA_IDLE);}
                p.clip.tick(dt2);if(p.clip.done&&p.locked){p.locked=false;p.attacking=false;p.setWAnim(p.ground?WA_IDLE:WA_JUMP_DOWN,true);}}
                break;
            default: // NIGHTBORNE
                if(!p.locked){
                    if(pMelee){p.setNBAnim(NB_ATTACK,true);PlayCharacterVoice(p.charType,0);}
                    else if(pRanged){p.setNBAnim(NB_ATTACK,true);PlayCharacterVoice(p.charType,0);}
                    else if(pDash){p.setNBAnim(NB_ATTACK,true);PlaySound(sndDash);}
                }
                {float mvx=0;
                if(!p.locked){if(pL){mvx=-WALK_SPD;p.left=true;}if(pR){mvx=WALK_SPD;p.left=false;}}
                if(p.ground&&!p.locked&&pJump) p.vy=JUMP_VEL;
                p.vx=mvx;p.vy+=GRAVITY*dt2;p.x+=p.vx*dt2;p.y+=p.vy*dt2;
                float gT=GROUND_Y-p.dH();if(p.y>=gT){p.y=gT;p.vy=0;p.ground=true;}else p.ground=false;
                p.x=clamp(p.x,0.0f,(float)WORLD_W-p.dW());
                if(!p.locked) p.setNBAnim(mvx?NB_RUN:NB_IDLE);
                p.clip.tick(dt2);if(p.clip.done&&p.locked){p.locked=false;p.attacking=false;p.setNBAnim(NB_IDLE,true);}}
                break;
            }
        }


        // Camera follows P1
        camX=clamp(players[0].cx()-SW*0.4f,0.0f,(float)(WORLD_W-SW));

        // ── DEMON AI (targets nearest player) ─────────────────
        for(int di=0;di<DN;di++){
            Demon& d=demons[di];
            if(d.state==DS_DEAD){d.clip.tick(dt2);continue;}
            if(d.atkCD>0) d.atkCD-=dt2; if(d.atkHitCD>0) d.atkHitCD-=dt2;
            float ncx=nearPCX(d.cx());
            float dx=ncx-d.cx(),dist=fabsf(dx);
            // Only flip direction if player is significantly to one side (prevents splitting at close range)
            if(!d.locked&&fabsf(dx)>30) d.left=(dx<0);
            if(!d.locked){
                if(dist<D_ATKRNG&&d.atkCD<=0){d.state=DS_ATTACK;d.danim=DA_IDLE;d.setDA(DA_ATK,D_ATK_F,0.07f,false);d.atkHitCD=3;}
                else if(dist<D_DETECT) d.state=DS_CHASE; else d.state=DS_PATROL;
            }
            float mvx=0;
            if(!d.locked){
                if(d.state==DS_CHASE){mvx=(dx>0?1:-1)*D_CHASE;d.setDA(DA_WALK,D_WALK_F,0.09f,true);}
                else if(d.state==DS_PATROL){d.patrolT+=dt2;if(d.patrolT>2.5f){d.patrolT=0;d.patrolDir*=-1;}mvx=d.patrolDir*D_WALK;d.left=(d.patrolDir<0);d.setDA(DA_WALK,D_WALK_F,0.12f,true);}
            }
            d.vx=mvx;d.vy+=GRAVITY*dt2;d.x+=d.vx*dt2;d.y+=d.vy*dt2;
            float gT=GROUND_Y-d.dH();if(d.y>=gT){d.y=gT;d.vy=0;d.ground=true;}else d.ground=false;
            d.x=clamp(d.x,0.0f,(float)WORLD_W-d.dW());
            d.clip.tick(dt2);
            if(d.clip.done&&d.locked){d.locked=false;if(d.danim==DA_ATK){d.atkCD=1.5f;d.state=DS_CHASE;}else if(d.danim==DA_HIT) d.state=DS_CHASE;d.danim=DA_IDLE;d.setDA(DA_WALK,D_WALK_F,0.09f,true);}
        }

        // ── NBENEMY AI ────────────────────────────────────────
        for(int ni=0;ni<NBEN;ni++){
            NBEnemy& e=nbe[ni];
            if(e.dead){e.clip.tick(dt2);if(e.clip.done) e.dead=true;continue;}
            if(e.atkCD>0) e.atkCD-=dt2; if(e.atkHitCD>0) e.atkHitCD-=dt2;
            float ncx=nearPCX(e.cx());
            float dx=ncx-e.cx(),dist=fabsf(dx);
            // Only flip direction if player is significantly to one side (prevents splitting at close range)
            if(!e.locked&&fabsf(dx)>30) e.left=(dx<0);
            if(!e.locked){
                if(dist<D_ATKRNG+30&&e.atkCD<=0){e.state=DS_ATTACK;e.setDA(NB_ATTACK,true);e.atkHitCD=3;}
                else if(dist<D_DETECT+80) e.state=DS_CHASE; else e.state=DS_PATROL;
            }
            float mvx=0;
            if(!e.locked){
                if(e.state==DS_CHASE){mvx=(dx>0?1:-1)*(D_CHASE+20);e.setDA(NB_RUN);}
                else if(e.state==DS_PATROL){e.patrolT+=dt2;if(e.patrolT>2.5f){e.patrolT=0;e.patrolDir*=-1;}mvx=e.patrolDir*(D_WALK+10);e.left=(e.patrolDir<0);e.setDA(NB_RUN);}
            }
            e.vx=mvx;e.vy+=GRAVITY*dt2;e.x+=e.vx*dt2;e.y+=e.vy*dt2;
            float gT=GROUND_Y-e.dH();if(e.y>=gT){e.y=gT;e.vy=0;e.ground=true;}else e.ground=false;
            e.x=clamp(e.x,0.0f,(float)WORLD_W-e.dW());
            e.clip.tick(dt2);
            if(e.clip.done&&e.locked){e.locked=false;if(e.danim==NB_ATTACK){e.atkCD=1.4f;e.state=DS_CHASE;}if(e.hp<=0){e.dead=true;continue;}e.setDA(NB_IDLE,true);}
        }

        // ── LEVEL 2 MONUMENT MODE (no enemy spawning) ─────────────

        // ── COMBAT (per player) ───────────────────────────────
        for(int pi=0;pi<numPlayers;pi++){
            Player& p=players[pi];
            HitRect pHB=p.hitbox();
            auto inFacing=[&](float ecx)->bool{float dx=ecx-p.cx();return p.left?(dx<0):(dx>0);};
            auto inAOE=[&](float ecx)->bool{
                if(!p.aoeActive) return false;
                float dx=ecx-p.aoeX; if(fabsf(dx)>p.aoeR) return false;
                return p.aoeLeft?(dx<0):(dx>0);
            };
            struct AtkInfo{float range;bool isAOE;int dmg;};
            auto getAtk=[&]()->AtkInfo{
                if(p.charType==CHAR_ICE){
                    // Lyra: +15% damage for balance (healing Water needs lower damage)
                    if(p.anim==LA_MELEE)  return{L_MEL,false,(int)(20*1.15f)};  // 23
                    if(p.anim==LA_RANGED) return{L_RNG,false,(int)(15*1.15f)};  // 17
                    return{0,false,0};
                }else if(p.charType==CHAR_WATER){
                    // Water girl: -20% damage (healing ability compensates)
                    switch(p.wanim){
                        case WA_ATK1:    return{L_MEL,      false,(int)(20*0.8f)};      // 16
                        case WA_ATK2:    return{L_RNG,      false,(int)(15*0.8f)};      // 12
                        case WA_ATK3:    return{L_RNG*1.2f, false,(int)(25*0.8f)};      // 20
                        case WA_AIR_ATK: return{L_MEL*0.9f, false,(int)(18*0.8f)};      // 14
                        case WA_SP_ATK:  return{280,        true, (int)(40*0.8f)};      // 32
                        default:         return{0,false,0};
                    }
                }else{
                    switch(p.nbanim){
                        case NB_ATTACK: return{L_MEL*1.1f,false,22};
                        default:        return{0,false,0};
                    }
                }
            };
            auto tryHit=[&](float ecx,int& ehp)->bool{
                if(!p.attacking||p.dmgDealt||p.clip.frame<2) return false;
                AtkInfo atk=getAtk(); if(atk.range==0) return false;
                bool hit=atk.isAOE?inAOE(ecx):(fabsf(ecx-p.cx())<atk.range&&inFacing(ecx));
                if(!hit) return false;
                p.dmgDealt=true;PlaySound(sndDemonHit);ehp-=atk.dmg;if(ehp<0) ehp=0;
                return true;
            };
            // Player hits demons
            for(int di=0;di<DN;di++){
                Demon& d=demons[di];if(!d.alive()) continue;
                if(tryHit(d.cx(),d.hp)){
                    if(d.hp<=0){d.state=DS_DEAD;d.locked=false;d.danim=DA_IDLE;d.setDA(DA_DEAD,D_DEATH_F,0.07f,false);}
                    else if(!d.locked){d.state=DS_HIT;d.danim=DA_IDLE;d.setDA(DA_HIT,D_HIT_F,0.08f,false);}
                }
                // Demon hits player
                float dxp=p.cx()-d.cx();
                bool df=(d.left&&dxp<0)||(!d.left&&dxp>0);
                if(d.danim==DA_ATK&&d.locked&&d.clip.frame>=6&&d.clip.frame<=14&&d.atkHitCD>0&&d.atkHitCD<2.6f&&df){
                    if(HROverlap(pHB,d.hitbox())&&p.iframes<=0){
                        d.atkHitCD=-1;p.hp-=12;p.iframes=0.75f;PlayCharacterVoice(p.charType,1);
                        if(p.charType==CHAR_WATER&&!p.locked) p.setWAnim(WA_TAKE_HIT,true);
                        if(p.hp<=0){p.hp=0;appState=GAME_OVER;}
                    }
                }
            }
            // Player hits NBEnemies
            for(int ni=0;ni<NBEN;ni++){
                NBEnemy& e=nbe[ni];if(!e.alive()) continue;
                if(tryHit(e.cx(),e.hp)){
                    if(e.hp<=0){e.locked=true;e.setDA(NB_DEATH,true);}
                    else if(!e.locked) e.setDA(NB_IDLE,true);
                }
                float dxp=p.cx()-e.cx();
                bool ef=(e.left&&dxp<0)||(!e.left&&dxp>0);
                if(e.danim==NB_ATTACK&&e.locked&&e.clip.frame>=4&&e.clip.frame<=8&&e.atkHitCD>0&&e.atkHitCD<2.6f&&ef){
                    if(HROverlap(pHB,e.hitbox())&&p.iframes<=0){
                        e.atkHitCD=-1;p.hp-=15;p.iframes=0.75f;PlayCharacterVoice(p.charType,1);
                        if(p.charType==CHAR_WATER&&!p.locked) p.setWAnim(WA_TAKE_HIT,true);
                        if(p.hp<=0){p.hp=0;appState=GAME_OVER;}
                    }
                }
                if(e.hp<=0&&e.clip.done) e.dead=true;
            }
            // Player hits Obelisk (Main campaign or More Levels mode)
            if(obeliskActive&&!obelisk.destroyed){
                if(p.attacking&&!p.dmgDealt&&p.clip.frame>=2){
                    float dxOb=obelisk.x-p.cx(),distOb=fabsf(dxOb);
                    AtkInfo atk=getAtk();
                    if(atk.range>0&&distOb<atk.range+100){
                        p.dmgDealt=true;PlaySound(sndDemonHit);obelisk.hp-=atk.dmg;
                        if(obelisk.hp<=0){obelisk.hp=0;obelisk.destroyed=true;}
                    }
                }
            }
        }

        // ── DRAW ─────────────────────────────────────────────
        BeginDrawing(); ClearBackground({68,82,108,255});
        // Draw appropriate background for current level
        if(currentLevel==1||(!moreLevelsMode&&currentLevel>=2)){
            // Main campaign always uses forest (Level 1) background
            for(int i=0;i<NL;i++) DrawBg(bgTex[i],camX,bgPar[i]);
        } else if(currentLevel==2&&moreLevelsMode){
            for(int i=0;i<NL2;i++) DrawBg(bgTexL2[i],camX,bgParL2[i]);
        } else { // Level 3 More Levels — The Dawn
            for(int i=0;i<NL3;i++) DrawBg(bgTexL3[i],camX,bgParL3[i]);
        }

        // Update and draw obelisk (13-frame idle animation, single row) - only after cutscene 2
        if(obeliskActive){
            obelisk.clip.tick(dt);
            if(obelisk.clip.done) obelisk.clip.frame=0;
            obelisk.frame=obelisk.clip.frame%13;
        }

        if(obeliskActive&&!obelisk.destroyed){
            float obsW=obelisk.dW(),obsH=obelisk.dH();
            int frameX=obelisk.frame*ObeliskBoss::FRAME_W;  // 13 frames in one row
            DrawTexturePro(obelisk.sprite,{(float)frameX,0,(float)ObeliskBoss::FRAME_W,(float)ObeliskBoss::FRAME_H},
                {obelisk.x-obsW*0.5f-camX,obelisk.y-obsH,obsW,obsH},{0,0},0,WHITE);
            DrawHPBar(obelisk.x-camX-obsW*0.25f,obelisk.y-obsH-20,obsW*0.5f,obelisk.hp,obelisk.maxHp,{255,180,0,255});
        }

        // Draw all players
        for(int pi=0;pi<numPlayers;pi++){
            Player& p=players[pi];
            bool blink=(p.iframes>0)&&((int)(p.iframes*10)%2==0);
            Color tint=blink?Color{255,80,80,160}:WHITE;

            // AOE visual — directional half-circle using CircleSector (no masking hack)
            // Skip visual for Water's SP_ATK (damage only, no circle)
            if(p.aoeActive&&!(p.charType==CHAR_WATER&&p.wanim==WA_SP_ATK)){
                float prog=p.aoeDur>0?1.0f-(p.aoeTimer/p.aoeDur):1.0f;
                float r=p.aoeR*prog;
                if(r>1.0f){
                    Color ac =(p.charType==CHAR_WATER)?Color{0,200,255,80}:Color{160,0,255,80};
                    Color arc=(p.charType==CHAR_WATER)?Color{0,220,255,200}:Color{200,100,255,200};
                    Vector2 ctr={p.cx()-camX, p.cy()};
                    // facing right: sector covers -90..90 (right half)
                    // facing left:  sector covers  90..270 (left half)
                    float sa=p.aoeLeft?90.0f:-90.0f;
                    float ea=p.aoeLeft?270.0f:90.0f;
                    DrawCircleSector(ctr,r,sa,ea,24,ac);
                    DrawCircleSectorLines(ctr,r,sa,ea,24,arc);
                }
            }

            // In Frame Debug mode: draw at normalised height (240px) so all chars are comparable
            const float FD_NORM_H=240.0f;
            auto normDest=[&](float rawW,float rawH)->Rectangle{
                float scale=FD_NORM_H/rawH;
                float nw=rawW*scale,nh=FD_NORM_H;
                float nx=p.x-camX+(rawW-nw)*0.5f;
                float ny=GROUND_Y-nh;
                return {nx,ny,nw,nh};
            };

            if(p.charType==CHAR_ICE){
                const float CRP=6.0f;
                float fx=(float)(p.clip.frame*LFW);
                float srcX=p.left?fx+LFW-CRP:fx+CRP;
                float srcW=p.left?-(float)(LFW-CRP*2):(float)(LFW-CRP*2);
                float srcY=(float)(p.row*LFH)+CRP;
                float srcH=(float)(LFH-CRP*2);
                Rectangle dst=frameDebugMode?normDest(p.dW(),p.dH()):Rectangle{p.x-camX,p.y,p.dW(),p.dH()};
                DrawTexturePro(lyraSheet,{srcX,srcY,srcW,srcH},dst,{0,0},0,tint);
            }else if(p.charType==CHAR_WATER){
                const WaterAnimDef& d=WA[p.wanim];int fr=clamp(p.clip.frame,0,d.frames-1);
                float srcX=(float)(fr*WFW);
                float srcW=p.left?-(float)WFW:(float)WFW;
                Rectangle dst=frameDebugMode?normDest(p.dW(),p.dH()):Rectangle{p.x-camX,p.y,p.dW(),p.dH()};
                DrawTexturePro(waterSheet,{srcX,(float)(d.row*WFH),srcW,(float)WFH},dst,{0,0},0,tint);
            }else{
                const NBAnimDef& d=NBA[p.nbanim];int fr=clamp(p.clip.frame,0,d.frames-1);
                float srcX=(float)((d.col+fr)*NBFW);
                float srcW=p.left?-(float)NBFW:(float)NBFW;
                Rectangle dst=frameDebugMode?normDest(p.dW(),p.dH()):Rectangle{p.x-camX,p.y,p.dW(),p.dH()};
                DrawTexturePro(nbSheet,{srcX,(float)(d.row*NBFH),srcW,(float)NBFH},dst,{0,0},0,tint);
                if((debugNBIdle||debugAnimDetail)&&p.nbanim==NB_IDLE){
                    char frameStr[32];
                    if(debugAnimDetail) snprintf(frameStr,32,"F:%d/%d T:%.3f",p.clip.frame,(int)d.frames,p.clip.timer);
                    else                snprintf(frameStr,32,"Frame:%d/%d",p.clip.frame,(int)d.frames);
                    DrawText(frameStr,(int)(p.x-camX-50),(int)(p.y-35),14,{255,200,100,255});
                }
            }
            // Frame Debug: draw ground-level reference line and hitbox outline
            if(frameDebugMode){
                DrawRectangleLinesEx({p.x-camX,GROUND_Y-FD_NORM_H,p.dW(),FD_NORM_H},1,{Color{255,255,0,80}});
            }
            // Player label (multiplayer)
            if(numPlayers>1){
                char lbl[4]; snprintf(lbl,4,"P%d",pi+1);
                DrawText(lbl,(int)(p.x-camX+p.dW()*0.5f-8),(int)(p.y-22),18,CharCol(p.charType));
            }
        }

        // Demon slimes
        for(int di=0;di<DN;di++){
            Demon& d=demons[di];
            if(!d.alive()) continue;  // Skip dead demons completely
            Texture2D* fr; switch(d.danim){case DA_WALK:fr=dWalk;break;case DA_ATK:fr=dAtk;break;case DA_HIT:fr=dHit;break;case DA_DEAD:fr=dDeath;break;default:fr=dIdle;}
            int fi=clamp(d.clip.frame,0,d.clip.maxF-1); Texture2D& ft=fr[fi];
            float sx=d.left?0:(float)ft.width,sw=d.left?(float)ft.width:-(float)ft.width;
            DrawTexturePro(ft,{sx,0,sw,(float)ft.height},{d.x-camX,d.y,d.dW(),d.dH()},{0,0},0,WHITE);
            DrawHPBar(d.x-camX,d.y-16,d.dW(),d.hp,d.maxHp,{220,50,50,255});
        }
        // NightBorne enemies
        for(int ni=0;ni<NBEN;ni++){
            NBEnemy& e=nbe[ni]; if(e.hp<=0&&e.dead) continue;
            const NBAnimDef& d=NBA[e.danim];int fr=clamp(e.clip.frame,0,d.frames-1);
            // Fix: Read the same frame column regardless of facing direction, only flip the width
            float srcX=(float)((d.col+fr)*NBFW);
            float srcW=e.left?-(float)NBFW:(float)NBFW;
            DrawTexturePro(nbSheet,{srcX,(float)(d.row*NBFH),srcW,(float)NBFH},{e.x-camX,e.y,e.dW(),e.dH()},{0,0},0,{220,160,255,255});
            if(e.alive()) DrawHPBar(e.x-camX,e.y-16,e.dW(),e.hp,e.maxHp,{160,50,220,255});

            // Debug frame counter for enemy Nightborne idle
            if((debugNBIdle||debugAnimDetail)&&e.danim==NB_IDLE){
                char frameStr[32];
                if(debugAnimDetail)
                    snprintf(frameStr,32,"F:%d T:%.2f",e.clip.frame,e.clip.timer);
                else
                    snprintf(frameStr,32,"Fr:%d/%d",e.clip.frame,(int)d.frames);
                DrawText(frameStr,(int)(e.x-camX-30),(int)(e.y-25),11,{255,200,100,255});
            }
        }

        // HP bars (P1 top-left, P2 top-right)
        for(int pi=0;pi<numPlayers;pi++){
            Player& p=players[pi];
            Color hc=CharCol(p.charType);
            float bx=(pi==0)?10.0f:(pi==1)?(float)(SW-214):SW-214.0f;
            float by=(pi<2)?10.0f:40.0f;
            DrawRectangle((int)bx,(int)by,204,22,{15,15,25,210});
            DrawRectangle((int)bx+2,(int)by+2,(int)(200.f*p.hp/100),18,hc);
            DrawRectangleLines((int)bx,(int)by,204,22,{180,200,255,200});
            char pn[8]; snprintf(pn,8,"P%d[%s]",pi+1,CharName(p.charType));
            DrawText(pn,(int)bx+4,(int)by+4,12,WHITE);
        }

        // Enemy counter
        int ad=0; for(int i=0;i<DN;i++) if(demons[i].alive()) ad++;
        int an=0; for(int i=0;i<NBEN;i++) if(nbe[i].alive()) an++;
        if(currentLevel==1&&!obeliskActive){
            DrawText(TextFormat("Slimes %d/%d  NightBorne %d/%d",ad,DN,an,NBEN),8,SH-20,13,{200,180,255,180});
        } else if(obeliskActive){
            DrawText("Destroy the Monument!",8,SH-20,13,{255,200,100,180});
        } else {
            DrawText(TextFormat("Enemies: %d",ad+an),8,SH-20,13,{200,180,255,180});
        }

        // ── Level 1 Complete (main campaign only, before obelisk phase): go to Cutscene 2 ──
        if(currentLevel==1&&!obeliskActive&&!moreLevelsMode&&ad==0&&an==0&&appState==GAME_PLAYING){
            appState=CUTSCENE_MONUMENT;
            csL3ElFrame=0;csL3ElTimer=0;csL3ElBobTime=0;
            csL3DialogLine=0;csL3DialogChar=0;csL3TypingTimer=0;csL3LineTimer=0;
            PlayMusicStream(witchFinalTalk);
            StopMusicStream(openingMusic);
        }
        // ── More Levels Level 2 Complete ──────────────────────────
        if(currentLevel==2&&moreLevelsMode&&ad==0&&an==0&&appState==GAME_PLAYING){
            appState=LEVEL_COMPLETE;
            levelCompleteTimer=0.0f;
            StopMusicStream(openingMusic);
            PlayMusicStream(nextLevelMusic);
        }
        // ── More Levels Level 3 Complete ──────────────────────────
        if(currentLevel==3&&moreLevelsMode&&ad==0&&an==0&&appState==GAME_PLAYING){
            appState=LEVEL_COMPLETE;
            levelCompleteTimer=0.0f;
            StopMusicStream(openingMusic);
            PlayMusicStream(nextLevelMusic);
        }

        // ── Obelisk Win trigger (obelisk destroyed) ─────
        if(obeliskActive && obelisk.destroyed && appState==GAME_PLAYING){
            appState=CUTSCENE_FINAL_VICTORY;
            csVicElFrame=0;csVicElTimer=0;csVicElBobTime=0;
            csVicDialogLine=0;csVicDialogChar=0;csVicTypingTimer=0;csVicLineTimer=0;
            vicFadeTimer=0;
            StopMusicStream(openingMusic);
            PlayMusicStream(witchDeathTalk);
        }

        // ── Legacy NB debug indicator ──────────────────────────
        if(debugNBIdle||debugAnimDetail){
            DrawText("NB DEBUG: ",8,SH-38,12,{255,200,100,255});
            if(debugNBIdle) DrawText("D=Slow Idle  G=Timer Detail",100,SH-38,12,{200,150,100,255});
            if(debugAnimDetail) DrawText("Showing: Frame / Timer",100,SH-38,12,{200,150,100,255});
        }

        // ── Frame Debug Mode overlay ────────────────────────────
        if(frameDebugMode){
            // Animation name helpers
            static const char* iceNames[]={"IDLE","RUN","DASH","RANGED","MELEE"};
            static const char* waterNames[]={"IDLE","WALK","SURF","JUMP_UP","JUMP_DN","AIR_ATK","TUMBLE","ATK1","ATK2","ATK3","SP_ATK","HEAL","DEFEND","TAKE_HIT","DEATH"};
            static const char* nbNames[]={"IDLE","RUN","ATTACK","HURT","DEATH"};

            // ── Flicker detection ──────────────────────────────
            for(int pi=0;pi<numPlayers;pi++){
                Player& p=players[pi];
                int curAnim=-1,curFrame=p.clip.frame;
                bool looping=false;
                if(p.charType==CHAR_ICE){curAnim=(int)p.anim;looping=(p.anim==LA_IDLE||p.anim==LA_RUN);}
                else if(p.charType==CHAR_WATER){curAnim=(int)p.wanim;looping=WA[p.wanim].loop;}
                else{curAnim=(int)p.nbanim;looping=NBA[p.nbanim].loop;}

                // Flicker = frame went backwards on a non-looping anim in same animation
                if(curAnim==dbgPrevAnim[pi]&&!looping&&curFrame<dbgPrevFrame[pi]&&dbgPrevFrame[pi]>1)
                    dbgFlicker[pi]=true;
                else
                    dbgFlicker[pi]=false;

                dbgPrevAnim[pi]=curAnim;
                dbgPrevFrame[pi]=curFrame;
            }

            // ── Slow-mo indicator (top-left corner) ─────────────
            DrawRectangle(0,0,320,30,Color{0,0,0,180});
            DrawText(TextFormat("FRAME DEBUG  %.0fx SLOW",FRAME_DEBUG_SLOW*100.0f/100.0f),6,6,18,Color{50,220,80,255});

            // ── Per-player panel (top-right area) ───────────────
            for(int pi=0;pi<numPlayers;pi++){
                Player& p=players[pi];

                // Gather anim state
                int curAnim=0,maxFrame=1,curFrame=p.clip.frame;
                float timer=p.clip.timer;
                const char* animName="?";
                bool looping=false;
                if(p.charType==CHAR_ICE){
                    curAnim=(int)p.anim;
                    if(curAnim<5) animName=iceNames[curAnim];
                    maxFrame=p.clip.maxF;
                    looping=(p.anim==LA_IDLE||p.anim==LA_RUN);
                } else if(p.charType==CHAR_WATER){
                    curAnim=(int)p.wanim;
                    if(curAnim<15) animName=waterNames[curAnim];
                    maxFrame=WA[p.wanim].frames;
                    looping=WA[p.wanim].loop;
                } else if(p.charType==CHAR_NIGHTBORNE){
                    curAnim=(int)p.nbanim;
                    if(curAnim<5) animName=nbNames[curAnim];
                    maxFrame=NBA[p.nbanim].frames;
                    looping=NBA[p.nbanim].loop;
                }

                // Panel layout: stack right side, 300 wide x 90 tall per player
                float px2=(float)(SW-310),py2=10.0f+pi*100.0f;
                Color panelBg=dbgFlicker[pi]?Color{80,10,10,210}:Color{10,10,30,210};
                Color borderCol=dbgFlicker[pi]?Color{255,60,60,255}:Color{80,120,200,200};
                DrawRectangle((int)px2,(int)py2,300,90,panelBg);
                DrawRectangleLinesEx({px2,py2,300,90},2,borderCol);

                // Header: P# + char name
                char hdr[48];snprintf(hdr,48,"P%d: %s",pi+1,CharName(p.charType));
                DrawText(hdr,(int)(px2+8),(int)(py2+6),16,CharCol(p.charType));

                // Anim name + loop indicator
                char animLine[64];snprintf(animLine,64,"Anim: %s [%d]%s",animName,curAnim,looping?" (loop)":"");
                DrawText(animLine,(int)(px2+8),(int)(py2+26),14,WHITE);

                // Frame counter bar + numbers
                char frameLine[48];snprintf(frameLine,48,"Frame: %d / %d   T: %.3f",curFrame,maxFrame,timer);
                DrawText(frameLine,(int)(px2+8),(int)(py2+44),14,Color{100,220,255,255});

                // Mini frame progress bar
                float barW=280,barFill=(maxFrame>0)?(barW*curFrame/maxFrame):0;
                DrawRectangle((int)(px2+8),(int)(py2+64),(int)barW,10,Color{30,30,60,200});
                DrawRectangle((int)(px2+8),(int)(py2+64),(int)barFill,10,dbgFlicker[pi]?Color{255,80,80,255}:Color{80,180,255,255});
                DrawRectangleLines((int)(px2+8),(int)(py2+64),(int)barW,10,Color{60,80,120,200});

                // Flicker warning
                if(dbgFlicker[pi]){
                    DrawText("!! FLICKER",(int)(px2+200),(int)(py2+6),14,Color{255,80,80,255});
                }
            }
        }

        } // end if(appState==GAME_PLAYING)
        EndDrawing();
    }

    StopMusicStream(openingMusic);UnloadMusicStream(openingMusic);
    StopMusicStream(witchTalk);UnloadMusicStream(witchTalk);
    UnloadSound(sndMelee);UnloadSound(sndRanged);UnloadSound(sndDash);UnloadSound(sndDemonHit);
    for(int i=0;i<2;i++){UnloadSound(sndKinichAtk[i]);UnloadSound(sndKinichHit[i]);}
    for(int i=0;i<2;i++){UnloadSound(sndKachinaAtk[i]);UnloadSound(sndKachinaHit[i]);}
    UnloadSound(sndKAtk);UnloadSound(sndKHeavy);UnloadSound(sndMAtk);UnloadSound(sndMHit);
    CloseAudioDevice();
    for(int i=0;i<NL;i++) UnloadTexture(bgTex[i]);
    UnloadTexture(menuBg);UnloadTexture(layer3);
    UnloadTexture(lyraSheet);UnloadTexture(waterSheet);UnloadTexture(nbSheet);UnloadTexture(joystickTex);
    FreeSeq(dIdle,D_IDLE_F);FreeSeq(dWalk,D_WALK_F);FreeSeq(dAtk,D_ATK_F);FreeSeq(dHit,D_HIT_F);FreeSeq(dDeath,D_DEATH_F);
    FreeSeq(elIdle,EL_IDLE_F);FreeSeq(elShadow,EL_IDLE_F);
    CloseWindow();return 0;
}
