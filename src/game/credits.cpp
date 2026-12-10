// Track B1 partial draft. Offsets are observed fields, not asserted class names.
// What it holds: the credits screen (ShowCredits) - pages and items from credits.val with fades, a
// background movie (credits.bik), "fire text" and smoke art, extra delays and a quit hotkey.
// Talks to: widgetwin (runs it as a menu), uistyle, gart, uidraw, musicplr, random.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/halfblack.h"
#include "game/menu.h"
#include "game/gart.h"
#include "game/menustate.h"
#include "game/mathutil.h"
#include <math.h>
void* operator new(unsigned long size, const char* tag);
void* operator new[](unsigned long,const char*);
extern "C" {
}



class CreditsFade;
class CreditsKeyEnabler;





extern "C" {
// A menu item built one field at a time (the default one ends a list).
struct CreditItemFields : MenuItem {
    CreditItemFields(void);
};
extern f32 gCreditsHoldTime;

// Unsized address view reproduces original absolute access to the known 4-byte object.
extern f32 __float_epsilon[];
extern CreditsFade* gCreditsFade;
extern void* gCreditBackground;
extern CreditsKeyEnabler* gCreditsKeyEnabler;
extern u8 gCreditsSkippable;

void UiAnimeTick(int, f32*, f32);
void StartSpecialUiAnime(const char*);
int GetSpecialUiAnimeState(const char*);
f32 GetUIFrameTime(void);
void SetWidgetWindowResult(int);
void SuppressKeySound(void);
void SkipWindowCloseSound(void);
int CanSkipCredits(void);

void SetCreditItemType(CreditItemFields* self, int kind);
void* GetCreditsFade(void);
void* GetCreditBackground(void);
void SetupCreditAnimeItem(CreditItemFields* self);
void SetupCreditBackgroundItem(CreditItemFields* self);
void SetupCreditFadeItem(CreditItemFields* self);
int fn_802645C0(void);
f32 fn_80264588(void);
void fn_802645EC(void);
void StartCreditsFadeIn(void);
void CreditsFadeInTick(int which, f32* out, f32 t);
void StartCreditsFadeOut(void);
void CreditsFadeOutTick(int which, f32* out, f32 t);
int CanSkipCredits(void);

// Physical views, not claims about original class or field names.
struct CreditListHeader {
    ~CreditListHeader(void) {items=0;count=0;capacity=0;}
    MenuState** items;int count,capacity;
};
struct CreditStateListFields : public CreditListHeader {
void Append(MenuState* value){MenuState** data=items;int index=count++;data[index]=value;}

    CreditStateListFields(void) {items=storage;capacity=50;count=0;}
    ~CreditStateListFields(void) {}
    MenuState* storage[50];
};
extern CreditStateListFields gCreditStates;

extern "C++" void operator delete(void* p);
unsigned long strlen(const char*);
void AddCreditsQuitHotkey(CreditItemFields* self);
}
extern "C" {

void FadeInCredits(void);
void FadeOutCredits(void);

// The actual startup stores identify a 20-byte sentinel, rather than 24.
CreditStateListFields gCreditStates;
CreditsFade* gCreditsFade;
void* gCreditBackground;
CreditsKeyEnabler* gCreditsKeyEnabler;
u8 gCreditsSkippable;


void* __construct_new_array(void*,void*,void*,unsigned long,unsigned long);
extern "C++" void operator delete[](void* p);
int strcasecmp(const char*,const char*);
void ParseCreditItem(CreditItemFields*,ValueNode*);
void SetUiAnimFile(const char*);
}
extern "C" {
int ShowCreditsPage(ValueNode* node);

void GamePanic(const char*,...);
void ParseCreditItem(CreditItemFields* self,ValueNode* node);

struct CreditTextDescFields {
    const char* resource;f32 angleMin,angleMax,speedMin,speedMax;
    f32 accelerationX,accelerationY,spinMin,spinMax;int capacity;f32 emissionRate;
    f32 lifetime,fadeTime,size,sizeDelta;
};
struct CreditGlyphStorageObservedNew {CreditGlyphStorageObservedNew(int n,const char* tag);~CreditGlyphStorageObservedNew(){items=0;count=0;capacity=0;}void* items;int count,capacity;};
struct CreditGlyphBatchFields:CreditGlyphStorageObservedNew {CreditGlyphBatchFields(int n,const char* tag="dsa_buf");~CreditGlyphBatchFields(){operator delete[](allocation);}void* allocation;f32 inverseX,inverseY,inverseZ,elapsed;};
struct CreditFontGroupFields {CreditFontGroupFields(const CreditTextDescFields&);~CreditFontGroupFields();void Spawn(const ValPoint&);CreditTextDescFields desc;gArtSet* resource;CreditGlyphBatchFields glyphs;};
// The credits' menu states: menu items of type 5 point at one. MWCC emits their vtables in REVERSE declaration
// order, so they are declared here in the reverse of their .data order (lbl_803464F8 QuitHotkey, KeyEnabler,
// ExtraDelay, FireText, background, lbl_803466D8 fade), followed by the zero-filled space of this unit's
// weak IMenuState vtable copy.
// The fade that times the whole credits run; one lives on ShowCredits's stack (gCreditsFade points at it).
class CreditsFade : public MenuState {
public:
    CreditsFade(void);
    virtual ~CreditsFade(void);
    virtual void Enter(void);
    virtual void Update(void);

    f32 value;   // offset 0x18
    f32 saved;   // offset 0x1C
    f32 result;  // offset 0x20: seconds since the fade finished
};

// The credits' background: fire and smoke glyph sprays (gCreditBackground points at it).
class CreditBackgroundFields : public MenuState {
public:
    CreditBackgroundFields(void);
    virtual ~CreditBackgroundFields(void);
    virtual void Update(void);
    virtual void Unk20(void);
    virtual void Draw(void);

    CreditFontGroupFields fire;   // offset 0x18
    CreditFontGroupFields smoke;  // offset 0x78
};

// "firetext" item ("TextWoot"): types its text out, with sparks at the caret.
class CreditsFireText : public MenuState {
public:
    CreditsFireText(void);
    virtual ~CreditsFireText(void);
    virtual void Draw(void);
    void Set(void* f, const char* t, f32 delay);

    void* font;      // offset 0x18
    char text[150];  // offset 0x1C
    int length;      // offset 0xB4
    f32 offset;      // offset 0xB8: seconds before typing starts
};
typedef char CreditsFireTextSize[sizeof(CreditsFireText) == 0xBC ? 1 : -1];

// "ExtraDelay" item: swaps the text-hold time gCreditsHoldTime while its page is shown.
class CreditsExtraDelay : public MenuState {
public:
    CreditsExtraDelay(void);
    virtual ~CreditsExtraDelay(void);
    virtual void Enter(void);
    virtual void Exit(void);
    void Set(f32 v);

    f32 value;  // offset 0x18
    f32 saved;  // offset 0x1C
};

// "KeyEnabler" item: keys are allowed once its timer runs out (gCreditsKeyEnabler points at it).
class CreditsKeyEnabler : public MenuState {
public:
    CreditsKeyEnabler(void);
    virtual ~CreditsKeyEnabler(void);
    virtual void Enter(void);
    virtual void Update(void);
    void SetDuration(f32 d);

    f32 remaining;  // offset 0x18
    f32 duration;   // offset 0x1C
    u8 done;        // offset 0x20
};

// "QuitHotkey" item: any key ends the credits once keys are enabled.
class CreditsQuitHotkey : public MenuState {
public:
    CreditsQuitHotkey(void) {}
    virtual ~CreditsQuitHotkey(void);
    virtual int Key(int key);
};
typedef char CreditDescriptorSize[sizeof(CreditTextDescFields)==0x3C?1:-1];
typedef char CreditGroupSize[sizeof(CreditFontGroupFields)==0x60?1:-1];
typedef char CreditBackgroundSize[sizeof(CreditBackgroundFields)==0xD8?1:-1];
extern const CreditTextDescFields gCreditsFire;
extern CreditTextDescFields gCreditsSmoke;

}
inline CreditGlyphStorageObservedNew::CreditGlyphStorageObservedNew(int n,const char* tag){void* buffer=operator new[](n*32,tag);items=buffer;capacity=n;count=0;}
inline CreditGlyphBatchFields::CreditGlyphBatchFields(int n,const char* tag):CreditGlyphStorageObservedNew(n,tag),allocation(items){}
static inline void CreditGroupInit(CreditFontGroupFields* self,int capacity) {

    self->glyphs.inverseX=(1.0f)/MaxF((0.001f),self->desc.lifetime);
    self->glyphs.inverseY=(255.0f)/MaxF((0.001f),self->desc.lifetime);
    self->glyphs.inverseZ=(1.0f)/MaxF((0.001f),self->desc.fadeTime);
    self->glyphs.count=0;self->glyphs.elapsed=(0.0f);
}

inline CreditFontGroupFields::CreditFontGroupFields(const CreditTextDescFields& d):desc(d),resource(gArtGet(desc.resource)),glyphs(d.capacity){CreditGroupInit(this,d.capacity);}
extern "C" {

// Imported calls only; no reconstruction in the held AX/SPU range.
int GetCurrentSong(void);
void UpdateMusicTrackIndex(int);
ValueTable* TryLoadValueTable(const char*);
void FreeValueTable(ValueTable*);
int PushMovie(const char*);
int PopMovie(void);
extern const char* gCreditsMovie;
void ShowCredits(int before,u8 allowSkip,int after);

}
struct CreditVelocityArrayObservedNew {f32 values[2];};typedef char CreditVelocityArraySizeNew[sizeof(CreditVelocityArrayObservedNew)==8?1:-1];
struct CreditGlyphFields {
    ValPoint position;CreditVelocityArrayObservedNew velocity;f32 angle,angularVelocity,remaining;u32 glyph;
};
typedef char CreditGlyphSize[sizeof(CreditGlyphFields)==32?1:-1];
typedef char CreditGlyphStorageSize[sizeof(CreditGlyphStorageObservedNew)==12?1:-1];
typedef char CreditGlyphBatchSize[sizeof(CreditGlyphBatchFields)==32?1:-1];
static inline void CreditRemoveGlyph(CreditGlyphBatchFields* batch,int index) {
    if(index<0 || index>=batch->count)return;
    if(index!=batch->count-1){CreditGlyphFields* glyphs=(CreditGlyphFields*)batch->items;glyphs[index]=glyphs[batch->count-1];}
    batch->count--;
}
static inline void CreditUpdateGroup(CreditFontGroupFields* self,f32 delta) {
    int index=0;
    while(index<self->glyphs.count) {
        CreditGlyphFields* glyph=&((CreditGlyphFields*)self->glyphs.items)[index];
        glyph->remaining-=delta;
        if(glyph->remaining<__float_epsilon[0])CreditRemoveGlyph(&self->glyphs,index);
        else {f32& vx=glyph->velocity.values[0];f32& vy=glyph->velocity.values[1];
            f32 accelerationX=self->desc.accelerationX;vx+=accelerationX*delta;
            vy+=self->desc.accelerationY*delta;
            glyph->position.x+=vx*delta;
            glyph->position.y+=vy*delta;
            glyph->angle+=glyph->angularVelocity*delta;
            index++;
        }
    }
}
static inline f32 CreditDrawScaleObservedNew(const CreditFontGroupFields* self,const CreditGlyphFields* glyph){return self->desc.size+self->desc.sizeDelta*((1.0f)-glyph->remaining*self->glyphs.inverseX);}
static inline void CreditDrawGroup(CreditFontGroupFields* self,int index=0) {f32 lowerFadeBound;

  
  while (index < self->glyphs.count)
  {
    CreditGlyphFields *glyph = &((CreditGlyphFields *) self->glyphs.items)[index];

    f32 fade = self->glyphs.inverseZ * (self->desc.lifetime - glyph->remaining);
    f32 upperFadeBound = 1.0f;
    if (upperFadeBound < fade)
    {
      fade = 1.0f;
    }
    lowerFadeBound=0.0f;fade = (fade > lowerFadeBound) ? fade : 0.0f;
    int opacity = (int) (fade * (glyph->remaining * self->glyphs.inverseY));
    opacity = (opacity > 0) ? (opacity) : (0);
    opacity = (opacity < 255) ? (opacity) : (255);
    f32 scale = CreditDrawScaleObservedNew(self, glyph);
    u32 code = glyph->glyph;

    f32 yScale = scale * GetArtHeight(self->resource, glyph->glyph);
    f32 xScale = scale * GetPictureWidth(self->resource, glyph->glyph);
    DrawRotatedPicture(self->resource, code, (((u32) opacity) << 24) | 0xFFFFFF, glyph->position.x, glyph->position.y, 0.0f, xScale, yScale, glyph->angle);
    ++index;
  }

}
static inline void CreditDrawFireGroupObservedNew(CreditFontGroupFields* self) {f32 yScale;

  int index = 0;
  while (index < self->glyphs.count)
  {
    CreditGlyphFields *glyph = &((CreditGlyphFields *) self->glyphs.items)[index];

    f32 fade = self->glyphs.inverseZ * (self->desc.lifetime - glyph->remaining);
    f32 upperFadeBound = 1.0f;
    if (upperFadeBound < fade)
    {
      fade = 1.0f;
    }
    fade = (fade > 0.0f) ? (fade) : (0.0f);
    int opacity = (int) (fade * (glyph->remaining * self->glyphs.inverseY));
    opacity = (opacity > 0) ? (opacity) : (0);
    opacity = (opacity < 255) ? (opacity) : (255);
    f32 scale = CreditDrawScaleObservedNew(self, glyph);
    u32 code = glyph->glyph;

    yScale = scale * GetArtHeight(self->resource, glyph->glyph);
    f32 xScale = scale * GetPictureWidth(self->resource, glyph->glyph);
    DrawRotatedPicture(self->resource, code, (((u32) opacity) << 24) | 0xFFFFFF, glyph->position.x, glyph->position.y, 0.0f, xScale, yScale, glyph->angle);
    ++index;
  }

}
extern "C" {

void CalculateTextBounds(void*,const char*,f32,f32,f32*,f32*,f32*,f32*);
u32 GetUIStyleFlags(void*);
void DrawStyledLabel(void*,f32,f32,f32,f32,f32,f32,const char*,int,int);
void SpawnCreditsFire(f32,f32);

void CalculateScreenPosition(f32*,f32*,int,int);
f32 GetRandomFloatInRange(int,f32,f32);
int RandomInt(int,int);

}
inline void CreditFontGroupFields::Spawn(const ValPoint& position) {CreditFontGroupFields* self=this;
    self->glyphs.elapsed+=self->desc.emissionRate;
    if(self->glyphs.elapsed>(1.0f) && self->glyphs.count+1<=self->glyphs.capacity) {
        self->glyphs.elapsed-=(1.0f);
        CreditGlyphFields* glyph=&((CreditGlyphFields*)self->glyphs.items)[self->glyphs.count++];
        glyph->position.x=position.x;glyph->position.y=position.y;
        f32 angle=GetRandomFloatInRange(6,self->desc.angleMin,self->desc.angleMax);
        f32 speed=GetRandomFloatInRange(6,self->desc.speedMin,self->desc.speedMax);
        glyph->velocity.values[0]=speed*(f32)cos((f64)angle);
        glyph->velocity.values[1]=speed*(f32)sin((f64)angle);
        glyph->angle=GetRandomFloatInRange(6,(0.0f),(6.2831855f));
        glyph->angularVelocity=GetRandomFloatInRange(6,self->desc.spinMin,self->desc.spinMax);
        glyph->remaining=self->desc.lifetime;
        glyph->glyph=RandomInt(6,CountArtSetPictures(self->resource));
    }
}
extern "C" {
void SpawnCreditsFire(f32 x,f32 y);


const char* gCreditsMovie="credits.bik";
extern const CreditTextDescFields gCreditsFire={"cred_fire.art",3.1415927f/3.0f,2.0f*3.1415927f/3.0f,100.0f,200.0f,0.0f,200.0f,0.0f,0.0f,128,0.3f,0.5f,0.01f,1.5f,0.8f};
CreditTextDescFields gCreditsSmoke={"cred_smoke.art",3.0f*3.1415927f/7.0f,4.0f*3.1415927f/7.0f,30.0f,40.0f,-50.0f,0.0f,-3.1415927f/6.0f,3.1415927f/6.0f,1024,0.4f,1.5f,0.3f,0.5f,1.0f};
f32 gCreditsHoldTime=1.5f;
}

// Definitions ordered by validated original identity, not pair position.
extern "C" void ShowCredits(int before,u8 allowSkip,int after) {
    gCreditsSkippable=allowSkip;
    int previous=GetCurrentSong();UpdateMusicTrackIndex(1);
    if(before)FadeOutCredits();
    ValueTable* table=TryLoadValueTable("credits.val");
    if(table) {
        if(!PushMovie(gCreditsMovie))GamePanic("credits: failed to push my movie (%s) onto the stack!",gCreditsMovie);
        FadeInCredits();
        CreditBackgroundFields background;
        CreditsFade fade;
        ValueNode* node;int keepGoing;int index;keepGoing=1;index=0;
        while(keepGoing && (node=table->GetChild(index))!=0) {
            if(!strcasecmp(node->GetName(),"credits_page"))keepGoing=ShowCreditsPage(node);
            index++;
        }
        UpdateMusicTrackIndex(-1);FadeOutCredits();
        if(!PopMovie())GamePanic("credits: failed to pop my movie from the stack!");
        FreeValueTable(table);
    }
    if(after)FadeInCredits();
    UpdateMusicTrackIndex(previous);
}

extern "C" void SetCreditItemType(CreditItemFields* self, int kind) { self->type = kind; }

CreditItemFields::CreditItemFields(void) : MenuItem("", 123, 0, 0, 0) {}

extern "C" void ParseCreditItem(CreditItemFields* self,ValueNode* node) {
    const char* type=node->GetValue("type");
    if(!strcasecmp(type,"string")) {
        self->name=node->GetValue("name");
        SetCreditItemType(self,3);
        self->data=(void*)node->GetValue("text");self->arg0=0;
    } else if(!strcasecmp(type,"firetext")) {
        CreditsFireText* state=new("TextWoot") CreditsFireText;
        state->Set((void*)node->GetIntValue("style"),node->GetValue("text"),node->GetFloat("timer",(0.0f)));
        gCreditStates.Append(state);
        self->name=node->GetValue("name");SetCreditItemType(self,5);self->data=state;
    } else if(!strcasecmp(type,"extra_delay")) {
        CreditsExtraDelay* state=new("ExtraDelay") CreditsExtraDelay;
        state->Set(node->GetFloat("timer",(0.0f)));
        gCreditStates.Append(state);
        self->name=0;SetCreditItemType(self,5);self->data=state;
    } else if(!strcasecmp(type,"allow_keys")) {
        CreditsKeyEnabler* state=new("KeyEnabler") CreditsKeyEnabler;
        state->SetDuration(node->GetFloat("timer",(0.0f)));
        gCreditStates.Append(state);
        self->name=0;SetCreditItemType(self,5);self->data=state;
    } else GamePanic("ValTable_UIDialogMapping: can't handle item type '%s'",type);
}

extern "C" void SetupCreditAnimeItem(CreditItemFields* self) {
    self->name = "";
    SetCreditItemType(self, 8);
    self->data = (void*)UiAnimeTick;
    self->arg0 = 2;
}

extern "C" void SetupCreditBackgroundItem(CreditItemFields* self) {
    self->name = 0;
    SetCreditItemType(self, 5);
    self->data = GetCreditBackground();
}

extern "C" void SetupCreditFadeItem(CreditItemFields* self) {
    self->name = 0;
    SetCreditItemType(self, 5);
    self->data = GetCreditsFade();
}

extern "C" void AddCreditsQuitHotkey(CreditItemFields* self) {
    CreditsQuitHotkey* state=new("QuitHotkey") CreditsQuitHotkey;
    gCreditStates.Append(state);
    self->name=0;SetCreditItemType(self,5);self->data=state;
}

CreditsFade::CreditsFade(void) { gCreditsFade = this; }

CreditsFade::~CreditsFade(void) { gCreditsFade = 0; }

extern "C" void* GetCreditsFade(void) { return gCreditsFade; }

extern "C" f32 fn_80264588(void) {
    if (fn_802645C0()) return gCreditsFade->result;
    return (-1.0f);
}

extern "C" int fn_802645C0(void) { return (f32)__fabs((f64)gCreditsFade->value) <= __float_epsilon[0]; }

extern "C" void fn_802645EC(void) { gCreditsFade->saved = gCreditsHoldTime; }

void CreditsFade::Enter(void) {
    value = (0.5f);
    saved = gCreditsHoldTime;
    result = (0.0f);
}

void CreditsFade::Update(void) {
    if ((f32)__fabs(saved) <= __float_epsilon[0]) {
        Finish(0);
        SkipWindowCloseSound();
    }
    f32 next=value-GetUIFrameTime();
    value=(0.0f)>next?(0.0f):next;
    if(fn_802645C0())result+=GetUIFrameTime();
    next=saved-GetUIFrameTime();
    saved=(0.0f)>next?(0.0f):next;
}

CreditBackgroundFields::CreditBackgroundFields():fire(gCreditsFire),smoke(gCreditsSmoke){gCreditBackground=this;}

inline CreditFontGroupFields::~CreditFontGroupFields(){if(resource){gArtForget(resource);resource=0;}}
CreditBackgroundFields::~CreditBackgroundFields(){gCreditBackground=0;}

extern "C" void* GetCreditBackground(void) { return gCreditBackground; }

extern "C" void SpawnCreditsFire(f32 x,f32 y) {
    if((f32)__fabs((f64)GetUIFrameTime())<=__float_epsilon[0])return;
    f32 screenX,screenY;
    CalculateScreenPosition(&screenX,&screenY,(int)x,(int)y);
    screenX+=x-(f32)(int)x;screenY-=y-(f32)(int)y;
    CreditBackgroundFields* self=(CreditBackgroundFields*)gCreditBackground;
    ValPoint firePosition={screenX,screenY};self->fire.Spawn(firePosition);
    self=(CreditBackgroundFields*)gCreditBackground;
    ValPoint smokePosition={screenX,(5.0f)+screenY};self->smoke.Spawn(smokePosition);
}

void CreditBackgroundFields::Update(void) {
    CreditUpdateGroup(&fire,GetUIFrameTime());
    CreditUpdateGroup(&smoke,GetUIFrameTime());
}

void CreditBackgroundFields::Unk20(void) { Update(); }

void CreditBackgroundFields::Draw(void) {
    CreditDrawGroup(&smoke);CreditDrawFireGroupObservedNew(&fire);
}

CreditsFireText::CreditsFireText(void) {
    font=0;
    text[0]=0;length=0;offset=(0.0f);
}

void CreditsFireText::Set(void* f,const char* t,f32 delay) {
    font=f;int n=150;char* dst=text;
    while((*dst++=*t++)!=0) {if(--n<=0){dst[-1]=0;break;}}
    length=strlen(text);offset=delay;
}

struct CreditTextBoundsNew {f32 left,top,right,bottom;};
void CreditsFireText::Draw(void) {
    f32 elapsed=fn_80264588();
    if(elapsed<offset)return; {
        f32 progress=30.0f*(elapsed-offset);
        CreditTextBoundsNew full;
        CalculateTextBounds(font,text,(f32)x,(f32)y,&full.left,&full.top,&full.right,&full.bottom);
        int cutoff=(int)progress;
        bool complete=cutoff>length;
        if(complete)cutoff=length;
        else fn_802645EC();
        char savedByte=text[cutoff];text[cutoff]=0;int saved=savedByte;
        CreditTextBoundsNew partial;
        CalculateTextBounds(font,text,(f32)x,(f32)y,&partial.left,&partial.top,&partial.right,&partial.bottom);
        f32 delta=(full.right-full.left)-(partial.right-partial.left);
        f32 drawX=(f32)x;
        u32 flags=GetUIStyleFlags(font);
        if(flags&2)drawX-=delta;
        else if(flags&4)drawX-=(0.5f)*delta;
        DrawStyledLabel(font,drawX,(f32)y,(0.0f),full.right-full.left,full.bottom-full.top,(1.0f),text,0,0);
        text[cutoff]=saved;
        if(!complete) {
            f32 fraction=progress-(f32)cutoff;
            f32 caret=(f32)(int)(10.0f*fraction)+(full.left+partial.right-partial.left);
            SpawnCreditsFire(caret,(full.bottom+full.top)/2.0f);
        }
    }
}

CreditsExtraDelay::CreditsExtraDelay(void) {
    value = (0.0f);
    saved = (0.0f);
}

void CreditsExtraDelay::Set(f32 v) { value = v; }

void CreditsExtraDelay::Enter(void) {
    saved = gCreditsHoldTime;
    gCreditsHoldTime = value;
}

void CreditsExtraDelay::Exit(void) { gCreditsHoldTime = saved; }

CreditsKeyEnabler::CreditsKeyEnabler(void) {
    gCreditsKeyEnabler = this;
    duration = (0.0f);
}

CreditsKeyEnabler::~CreditsKeyEnabler(void) { gCreditsKeyEnabler = 0; }

void CreditsKeyEnabler::SetDuration(f32 d) { duration = d; }

void CreditsKeyEnabler::Enter(void) { done = 0; remaining = duration; }

void CreditsKeyEnabler::Update(void) {
    fn_802645EC();
    if (remaining > __float_epsilon[0]) remaining -= GetUIFrameTime();
    else done = 1;
}

int CreditsQuitHotkey::Key(int key) {
    if (CanSkipCredits()) { SetWidgetWindowResult(-1); return 1; }
    SuppressKeySound(); return 0;
}

extern "C" int ShowCreditsPage(ValueNode* node) {
    int count=0,index=0;ValueNode* child;
    while((child=node->GetChildAt(index))!=0) {
        if(!strcasecmp(child->GetName(),"item"))count++;
        index++;
    }
int allocated=count+5;CreditItemFields* items=new("credits_page_items") CreditItemFields[allocated];
    index=0;
    int secondIndex=0;
    while((child=node->GetChildAt(secondIndex))!=0) {
        if(!strcasecmp(child->GetName(),"item"))ParseCreditItem(&items[index++],child);
        secondIndex++;
    }
    SetupCreditAnimeItem(&items[index++]);
    SetupCreditBackgroundItem(&items[index++]);
    SetupCreditFadeItem(&items[index++]);
    AddCreditsQuitHotkey(&items[index]);
    MenuDesc desc={0,0,0,0,0};
    desc.layout=node->GetValue("layout");
    desc.items=items;
    SetUiAnimFile("a_credits.val");
    int result=UIDoMappedDialog(&desc,-999,-999,1);
    if(items)operator delete[]((char*)items-16);
    for(int i=0;i<gCreditStates.count;i++)delete gCreditStates.items[i];
    gCreditStates.count=0;
    return result!=-1;
}

extern "C" void StartCreditsFadeIn(void) { StartSpecialUiAnime("fade_in"); }

extern "C" void CreditsFadeInTick(int which, f32* out, f32 t) {
    UiAnimeTick(which, out, t);
    if (GetSpecialUiAnimeState("fade_in") == 2) { SkipWindowCloseSound(); SetWidgetWindowResult(0); }
}

extern "C" void FadeInCredits(void) {
    MenuItem items[]={
      MenuItem(StartCreditsFadeIn),
      MenuItem(CreditsFadeInTick),
      sMenuEnd
    };
    MenuDesc desc={"credits_fade.lyt",0,0,0,0};desc.items=items;
    UIDoMappedDialog(&desc,-999,-999,1);
}

extern "C" void StartCreditsFadeOut(void) { StartSpecialUiAnime("fade_out"); }

extern "C" void CreditsFadeOutTick(int which, f32* out, f32 t) {
    UiAnimeTick(which, out, t);
    if (GetSpecialUiAnimeState("fade_out") == 2) { SkipWindowCloseSound(); SetWidgetWindowResult(0); }
}

extern "C" void FadeOutCredits(void) {
    MenuItem items[]={
      MenuItem(StartCreditsFadeOut),
      MenuItem(CreditsFadeOutTick),
      sMenuEnd
    };
    MenuDesc desc={"credits_fade.lyt",0,0,0,0};desc.items=items;
    UIDoMappedDialog(&desc,-999,-999,1);
}

static inline bool CreditTimerDone(void){return gCreditsKeyEnabler && gCreditsKeyEnabler->done;}
extern "C" int CanSkipCredits(void){return CreditTimerDone() || gCreditsSkippable;}

CreditsQuitHotkey::~CreditsQuitHotkey(void) {}

CreditsExtraDelay::~CreditsExtraDelay(void) {}

CreditsFireText::~CreditsFireText(void) {}
