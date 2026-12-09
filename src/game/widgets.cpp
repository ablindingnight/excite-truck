#include <stddef.h>
#include "game/common.h"
#include "game/menu.h"
#include "game/strcopy.h"
#include "game/mathutil.h"
#include "game/rvec.h"
#include "game/menucustomview.h"
#include "game/uiwidget.h"
#include "game/stringlist.h"
#include "game/uitable.h"
#include "game/gart.h"
#include "game/gxcanvas.h"
#include "game/image.h"
#include "game/uicontext.h"
#include "game/gtext.h"
#include "game/fonttext.h"
#include "game/uidraw.h"
typedef Vec3 RotationVec;typedef Mat3 RotationMatrix;
void* GetBlinkerArt(long i);  // uiapi.cpp
// Saves the viewport and sets a new one; the destructor restores it (mrender.cpp).
#include "game/viewport.h"
static inline void SetMat3Row(Mat3* m,int row,float x,float y,float z){m->m[row][0]=x;m->m[row][1]=y;m->m[row][2]=z;}
static inline void SetUIVec3(UIVec3* v,float x,float y,float z){v->v[0]=x;v->v[1]=y;v->v[2]=z;}

struct RotatingChoiceDescriptorNew;
static inline float MapMinBranchNew(float a,float b){if(a<b)return a;return b;}
static inline float MapMaxBranchNew(float a,float b){if(a>b)return a;return b;}
extern "C" {extern const float lbl_805634A4,lbl_805634A8;}
static inline float PaletteNaturalLerp(float first,float last,float amount){return first+amount*(last-first);}
static inline float PaletteNaturalRemap(float value,float lower,float upper){float fraction=(value-lower)/(upper-lower);fraction=MapMinBranchNew(1.0f,fraction);return MapMaxBranchNew(fraction,0.0f);}
static inline float MapSpanRatioNew(float value,float origin,float extent){return(value-origin)/extent;}
static inline float MapScopeNew(float screen,float value,float span){float fraction=MapSpanRatioNew(value,0.0f,span);fraction=MapMinBranchNew(1.0f,fraction);fraction=MapMaxBranchNew(fraction,0.0f);return PaletteNaturalLerp(0.0f,screen,fraction);}
static inline int MapIntegerMinNew(int a,int b){if(a<b)return a;return b;}
// Anonymous widget-class fragment; no recovered TU or data ownership claim.
#include "game/binding.h"
typedef char BindingSize16[sizeof(Binding)==16?1:-1];
struct WidgetDispatch {virtual ~WidgetDispatch();virtual void Slot0c();virtual void Slot10();virtual void Slot14();virtual void Slot18();virtual void Slot1c(int,int);virtual void Slot20();virtual void Slot24(void*);virtual void Slot28();virtual void Slot2c();virtual void Slot30();virtual void Slot34();virtual void Slot38();virtual void Slot3c(int,int);virtual void Slot40(int,int);virtual void Slot44();virtual void Slot48();virtual void Slot4c();virtual void Slot50();virtual void Slot54();virtual void Slot58();virtual void Slot5c();virtual void Slot60();virtual int Slot64(int);virtual void Slot68();virtual void Slot6c();virtual int Slot70(int,int);virtual void Slot74(int,void*);virtual int Slot78();virtual void Slot7c();virtual void Slot80();virtual int Slot84();virtual const char* Slot88();};

struct CallbackPrefix {char prefix[0x254];unsigned char active,unknown255,flag256,flag257;int(*callback)(void*);void* context;};

struct ModelResourcePrefix {void* vtable;int resource;};
struct WidgetProperty {void* value;int key,bytes;void* buffer;};
// The factory identifies type/style and two separate integers at +0x88/+0x8c.
// name marks the start of string storage; its capacity is not established here.
struct WidgetDesc {
 u32 type;int flags;int x,y,kind,dx,dy;float scale;
 char style[0x20];char name[1];char unknown41[0x47];
 int field88,field8c;
 int style90,field94,field98,field9c,fielda0,fielda4;
};
// Observed canvas member only; this prefix does not establish the complete widget size.
struct gxCanvas;
struct CanvasWidgetPrefix {char prefix[0x244];gxCanvas* canvas;};
typedef char CanvasWidgetMemberOffset[((unsigned long)&((CanvasWidgetPrefix*)0)->canvas)==0x244?1:-1];
struct IntWatchPrefix {char prefix[0x254];int* value;};
struct FlagTextPrefix {char prefix[0x254];unsigned char* flag;};
struct WidgetFragment {inline int ProjectX(float scale,int index){return left+(int)(scale*(float)index);}inline int Left() const{return left;}inline int Top() const{return top;}
 void* vtable;
 int left,top,right,bottom,kind;
 unsigned char flag18,flag19,flag1a,enabled;
 float fadeIn,fadeOut,speedIn,speedOut;
 void* window;
 WidgetProperty properties[32];
 int propertyCount;unsigned char dirty,pad235[3];u32 group;int style;void* stylePtr;
 int x,y,width,height;
 const char* label;
 u32 unknown258,unknown25c,unknown260;
 int* value;
};
// Prefix only. Factory allocation is 0x368 for StaticText and 0x374 for CustomText.
// String storage starts at +0x268; its declared capacity and the unknown fields remain unproved.
typedef char WidgetPrefixSizeCheck[(sizeof(WidgetFragment)==0x268)?1:-1];
extern "C" {
void DrawTabBoxBackground(float,float,float,float);
void fn_802235B4(UIWidget*);void UpdateNavigationSelection(UIWidget*);

extern const float lbl_805634A0,lbl_805634A4,lbl_805634A8,lbl_805634AC,lbl_805634B0,lbl_805634B4;
float GetUIFrameTime();
int fn_8021525C();extern "C++" void operator delete[](void* p);
void InitializeWidgetFragment(UIWidget*,int,int,int,int,int);
void UpdateWidgetBounds(UILabel*);
extern "C++" void operator delete(void* p);
char* strcpy(char*,const char*);

void InitializeWidgetFragment(UIWidget* self,int left,int top,int right,int bottom,int kind);

void UpdateWidgetFadeAnimation(UIWidget*);
int memcmp(const void*,const void*,unsigned long);
void* memcpy(void*,const void*,unsigned long);
extern "C++" void* operator new[](unsigned long size, const char* tag);

void FocusNextWidget(void*);void UpdateWindowFocus(void*,void*);void FocusPrevWidget(void*);
void SetWidgetSize(UIWidget* self,int width,int height);
int AddWidgetNotify(UIWidget* self,int key,void* value,int bytes);
void fn_802194F4(UIWidget* self);
void ClearWidgetWindowFocus(UIWidget* self);
void FocusPrevFromWidget(UIWidget* self);

inline void WidgetMarkDirty(UIWidget* self){if(self->flag1a)self->dirty=1;}
inline void WidgetShow(UIWidget* self){if(!self->flag1a){self->flag1a=1;WidgetMarkDirty(self);}}
inline void WidgetHide(UIWidget* self){if(self->flag1a){WidgetMarkDirty(self);self->flag1a=0;}}
void UpdateWidgetFadeAnimation(UIWidget* self);
void FadeInWidget(UIWidget* self,float duration);
void AnimateWidgetFadeOut(UIWidget* self,float duration);


void DrawStyledTextWithEffects(int,int,int,const char*,u32);
void DrawStyledText(int,int,int,int,int,int,const char*,u32,unsigned char,float);
void ConvertTextRect(int,const char*,int,int,int*,int*,int*,int*);
inline int WidgetMinInt(int value,int limit){if(value<limit)return value;return limit;}
inline int WidgetMaxInt(int value,int limit){if(value>limit)return value;return limit;}
void UpdateWidgetBounds(UILabel* self);


void InitializeArtWidget(UIWidget*,int,const char*,int,int,int,bool);





// Window completion takes a signed result; callback contexts remain opaque.
void SetWidgetWindowResult(int result);





extern const char lbl_8055B8A4[3];




}

extern "C" {





}

extern "C" {
// Opaque method identities only; held bodies are not reconstructed.

}


struct Background;
struct BackgroundWidgetPrefix {
 char base[0x244];Background* active;const char* textureName;float amount;
 unsigned char flag250,flag251,pad252[2];int option;
};
typedef char BackgroundWidgetPrefixSizeCheck[(sizeof(BackgroundWidgetPrefix)==0x258)?1:-1];
extern "C" {

void UpdateBackgroundWidgets(Background*);void DrawBackgroundLayer(Background*);void FreeBackground(Background*);
}


struct WatchedChildPrefix {char base[0x254];void* watched;int kind;};
extern "C" {

unsigned char* fn_80216708();
}


struct WindowOffsetPrefix {char prefix[0x454];int x,y;};
struct WidgetWindowOffsetPrefix {char prefix[0x244];int x,y;unsigned char enabled;};
extern "C" {
void ResetMenuCursor(void*);
static inline float InlineWidgetMinimum(float value,float bound){if(value<bound)return value;return bound;}
static inline float InlineWidgetMaximum(float value,float bound){if(value>bound)return value;return bound;}
static inline void InlineOffsetSet(WidgetWindowOffsetPrefix* f,int x,int y){f->x=x;f->enabled=1;f->y=y;}
}


extern "C" {
extern const float lbl_805634E4,lbl_805634E8;
Background* CreateBackgroundWithTexture(const char*,unsigned char,unsigned char,int,float);
void ShowWindowGroup(void*,int,float);void HideWindowGroup(void*,int,float);
}


struct TimedAnimationPrefix {
 char base[0x244];unsigned char active,pad245[3];float elapsed,period;void* handle;
};
struct WatchedAnimationPrefix {
 TimedAnimationPrefix base;void* watched;float low,high;int option,mode;
};
typedef char TimedAnimationPrefixSize[(sizeof(TimedAnimationPrefix)==0x254)?1:-1];
extern "C" {
extern const float lbl_805634EC;
}


extern "C" {
extern int gLayoutWidth,gLayoutHeight;

}


struct IntegerAnimationPrefix {TimedAnimationPrefix base;int* watched;int low,high,step;};
struct ObservedScrollState {int size,visible,offset;};
struct ScrollAnimationPrefix {TimedAnimationPrefix base;int direction;ObservedScrollState* state;};
extern "C" {
extern const float lbl_805634C4;
}


#include "game/swfanim.h"
#include "game/dynotex.h"
void* operator new(unsigned long,const char*);
struct SwfWidgetPrefix {char base[0x244];SwfAnim* animation;unsigned char owned;};
extern "C" {


}


struct ObservedClipRect {int left,top,right,bottom;};
struct ObservedClipPrefix {char prefix[0x14];ObservedClipRect bounds;};
extern "C" {
void CopyClipBounds(ObservedClipPrefix* self,ObservedClipRect* out);
void SetBoundsFromRect(ObservedClipPrefix* self,const ObservedClipRect* in);
void ClampBoundsToRegion(ObservedClipPrefix* self,int left,int top,int right,int bottom);
}


struct ObservedValueProvider {virtual ~ObservedValueProvider();virtual void Read(void**,int*);virtual void Slot10();virtual void Slot14();virtual void Slot18();virtual void Slot1c();virtual void Slot20();virtual float Value();virtual void SetValue(float);};
struct ProviderWidgetPrefix {
 char base[0x244];unsigned char active,pad245[3];ObservedValueProvider* provider;
 void* first;void* second;int width;float elapsed;
};
extern "C" {

}


extern "C" {
}


struct NumericCaptionPrefix {char base[0x254];float scale,bias;int* value;const char* format;char text[1];};
typedef char NumericCaptionPrefixSize[(sizeof(NumericCaptionPrefix)==0x268)?1:-1];
extern "C" {

int sprintf(char*,const char*,...);void ReplacePeriodsWithSeparator(char*);
void UpdateNumericDisplay(UILabel*);
void UpdateNumericDisplay(UILabel* self);
}


struct ChoiceWidgetPrefix {char base[0x254];int* value;int count;int first,second,style;char unknown268[0x50];const char** choices;int* focus;int token;};
typedef char ChoiceWidgetPrefixSize[(sizeof(ChoiceWidgetPrefix)==0x2c4)?1:-1];
extern "C" {

int fn_80129BC4(UIWidget*);int* UpdateMenuEntries(void*,int,UIWidget*);
}


struct ChoiceWindowPrefix {char unknown[0x494];int depth;};
extern "C" {
void UpdateWindowMenuSelection(void*);void UpdateMenuSelection(void*);
}


extern "C" {

unsigned int CountNullTerminatedStrings(const char*);
unsigned int strlen(const char*);int MakeWidgetToken(int,int);void UpdateChoiceWidgetText(UILabel*);
}


extern "C" {
extern const char lbl_8055B87C[4];
void UpdateChoiceWidgetText(UILabel* self);
}


extern "C" {
void* fn_8021165C(int,int);

extern const u32 gColorBlack;
void FillCanvasRect(int,int,int,int,int);
}


struct ChoiceProviderData {u32 words[3];};
struct ChoiceProviderDispatch :ChoiceProviderData {
 virtual int Modal();virtual int Selected();virtual int AcceptsKeys();virtual void Slot14();virtual ~ChoiceProviderDispatch();virtual const char* Text();
 virtual void Previous();virtual void Next();virtual int HasPrevious();virtual int HasNext();
};
// Console layout witness: pointer fields are typed; prefix ownership and a 64-bit layout remain open.
struct ProviderChoicePrefix {
 char base[0x254]; // 0x000..0x253: observed prefix, not a recovered base class
 ChoiceProviderDispatch* provider; // 0x254
 int* focus; // 0x258
 int token; // 0x25C
 float previousTime,nextTime; // 0x260, 0x264
 int fontResource; // 0x268: passed to font measurement/text APIs, not a pixel height
};
extern "C" {
float GetElapsedSeconds();void SuppressKeySound();void UpdateUIPulse(int);
}


#include "game/uistyle.h"
struct ChoiceResourcePrefix {char base[0x2c4];int resource;};
extern "C" {
int AllocUIStyle(const UIStyleInputFields*);void ReleaseUIStyleRecord(int);
}



// Fixed-record menu prefix only; distinct from StringList. Complete size is unproved.
struct MenuEntryCountPrefix {void* entries;int unknown4,count;};
typedef char MenuEntryCountOffset8[((unsigned long)&((MenuEntryCountPrefix*)0)->count)==8?1:-1];
struct ObservedListViewport {int total,page,start;inline int Total() const{return total;}};
struct RowListPrefix {char base[0x244];StringList* list;ObservedListViewport* view;int unknown24c,columns,rows,rowHeight;int* selected;int direction;float elapsed;unsigned char active;};
static inline void SetListViewport(ObservedListViewport* view,int position){
 view->start=position;int limit=view->total-view->page;if(position>limit)view->start=limit;
 if(view->start<0)view->start=0;
}
static inline void SetListViewportValue(int position,ObservedListViewport* view){SetListViewport(view,position);}
extern "C" {
extern const char lbl_8055B880[2];
extern const float lbl_80563504,lbl_80563510;
int CalculateStyleTextHeight(int,const char*);void UpdateListSelection(UIWidget*);
typedef struct RowInputListNew {int unknown0,unknown4,count,version;} RowInputListNew;
typedef struct RowInputViewNew {int total,page,start;} RowInputViewNew;
typedef struct RowInputReceiverNew {void* vtable;int left,top,right,bottom,kind;unsigned char flag18,flag19,shown,enabled;char gap1c[0x218];unsigned char dirty;char gap235[15];RowInputListNew* list;RowInputViewNew* view;int unknown24c,columns,rows,rowHeight;int* selected;int direction;float elapsed;unsigned char active;} RowInputReceiverNew;
typedef char RowInputAddressWordSizeCheckNew[(sizeof(void*)==sizeof(int))?1:-1];
typedef char RowInputReceiverPrefixSizeCheckNew[(sizeof(RowInputReceiverNew)==0x26c)?1:-1];

void UpdateListSelection(UIWidget* self);
}


extern "C" {
extern const u32 gColorGray;

}

struct RowInputDispatch {virtual ~RowInputDispatch();virtual void Slot0c();virtual void Slot10();virtual void Slot14();virtual void Slot18();virtual void Slot1c(int,int);virtual void Slot20();virtual void Slot24();virtual void Slot28();virtual void Slot2c();virtual void Slot30();virtual void Slot34();virtual void Slot38();virtual void Slot3c();virtual void Slot40();virtual void Slot44();virtual void Slot48();virtual void Slot4c(int,int);virtual void Slot50();virtual void Slot54();virtual void Slot58();virtual void Slot5c();virtual void Slot60();virtual void Slot64();virtual void Slot68();virtual void Slot6c();virtual void Slot70();virtual void Slot74(int,void*);virtual int Slot78();virtual void Slot7c();virtual void Slot80();virtual int Slot84();virtual const char* Slot88();};

extern "C" {
int MakeWidgetToken(int x,int y);
}

extern "C" {
}
extern "C" {

// Forward declarations of functions defined further down (all decompiled; they were empty placeholders
// before 2026-11).
void InitializeArtWidget(UIWidget*,int,const char*,int,int,int,bool);
}

typedef UIXform ChoicePoseNew;
struct RotatingChoiceFieldsNew {char base[0x368];int resource;unsigned char mode;UIContext* pose;};
struct RotatingChoiceDescriptorNew {u32 first;int flags,x,y,width,height,kind;float scale;char name[0x64];u32 option84,gap88,gap8c,option90,option94,gap98,gap9c,gapa0;float rx,ry,rz;};
extern "C" {extern const float lbl_805634F0,lbl_805634F4,lbl_805634F8;}
static inline float ChoiceDotContractNew(float x,float y,float z,float a,float b,float c){return z*c+(x*a+y*b);}
static inline void ChoiceTransformVectorNew(const RotationMatrix* matrix,const Vec* input,RotationVec* out){const float (*m)[3]=matrix->m;if(out==input){float first,second,third;first=ChoiceDotContractNew(input->x,input->y,input->z,m[0][0],m[1][0],m[2][0]);second=ChoiceDotContractNew(input->x,input->y,input->z,m[0][1],m[1][1],m[2][1]);third=ChoiceDotContractNew(input->x,input->y,input->z,m[0][2],m[1][2],m[2][2]);out->x=first;out->y=second;out->z=third;}else{out->x=ChoiceDotContractNew(input->x,input->y,input->z,m[0][0],m[1][0],m[2][0]);out->y=ChoiceDotContractNew(input->x,input->y,input->z,m[0][1],m[1][1],m[2][1]);out->z=ChoiceDotContractNew(input->x,input->y,input->z,m[0][2],m[1][2],m[2][2]);}}

extern "C" {
static inline void ChoiceApplyOffsetNew(ChoicePoseNew* pose,const Vec* input){RotationVec translated;ChoiceTransformVectorNew(&pose->basis,input,&translated);pose->translation.v[0]+=translated.x;pose->translation.v[1]+=translated.y;pose->translation.v[2]+=translated.z;}
}

extern "C" {

}
struct SteppedFloatPrefix {char base[0x244];float* value;float minimum,maximum,step;void* image;int* focus;int token;float previousTime,nextTime;};
typedef char SteppedFloatPrefixObservedSize268[sizeof(SteppedFloatPrefix)==0x268?1:-1];
extern "C" {
extern float __float_epsilon[];extern const float lbl_80563508,lbl_8056350C,lbl_805634C8;
}
static inline float ObservedArrowOffset(const float* stamp){float now=GetElapsedSeconds();float fraction=PaletteNaturalRemap(0.3f+*stamp-now,0.0f,0.3f);return PaletteNaturalLerp(0.0f,10.0f,fraction);}
static inline u32 ObservedArrowColor(const float* stamp){float now=GetElapsedSeconds();float fraction=PaletteNaturalRemap(now-*stamp,0.0f,0.15f);int alpha=(int)PaletteNaturalLerp(255.0f,0.0f,fraction);return((u32)alpha<<24)|0x00ffffffu;}
extern "C" {

struct DragViewportPrefix {char base[0x244];ObservedListViewport* state;void* first;void* second;bool dragging;char gap251[3];int direction,grabX,grabY;};
extern const u32 gColorDarkGray,gColorWhite;void fn_80228E80(ObservedClipPrefix*,void*,int,int,int,int);void fn_80228DC4(ObservedClipPrefix*,void*,int,int,int,int);
void DebugPrint(const char*,...);

extern "C" {}
typedef UIContext CircularPoseTypedNew;
typedef struct CircularListTypedNew {int version;void* entries;int count;} CircularListTypedNew;
typedef struct CircularPaintNew {void* vtable;int left,top,right,bottom,kind;char gap18[0x22c];StringList* list;GTextFont* font;unsigned int color;float radius,rate;} CircularPaintNew;


extern "C" {
extern const float lbl_805634D8,lbl_80563528;extern const char lbl_8055B8A8[3];

}

extern "C" {u32 GetSelectionColor(UIWidget*,int);extern int gLayoutWidth,gLayoutHeight;}
struct SelectionDrawFieldsNew {char base[0x244];const char* labels[33];int count;int* selected;unsigned char available[33];char pad2f1[3];float widths[33];int icons[33];GTextFont* resource;float spacing,scale,scrollX,first,second,pulse;};
extern "C" {extern const float lbl_805634EC,lbl_805634F4,lbl_80563534;}
static inline float SelectionDrawTopNew(const UIWidget* self){return (240.0f)-(float)self->top;}
extern "C" {
// Selection half widths use ordinary load-before-product locals.
}

void fn_8022375C(UIWidget*);

struct LargeImage355 {char base[0x244];float x,y,width,height;int frame;const char* name;bool flag;char pad25d[3];void* image;int resource;};
extern int gScreenWidth,gScreenHeight;extern const float lbl_80563538;
int IsWidescreen();
inline int Round355(float value){return (int)(value<(0.0f)?value-(0.5f):(0.5f)+value);}
struct RollingRow;
#include "game/uilists.h"
#include "game/math_types.h"
typedef CycleList PaletteListTypedNew;typedef char CycleListSize28_391[sizeof(CycleList)==28?1:-1];

typedef struct PalettePaintNew {void* vtable;int left,top,right,bottom,kind;unsigned char flag18,flag19,shown,enabled;char gap1c[0x228];PaletteListTypedNew* list;GTextFont* resource;int count;float stamp,x,y,lineHeight,period,upper,lower,elapsed,nextStamp;int direction;RollingRow* rows;int* focus;int token;} PalettePaintNew;
// Observed initialized foreign address view only; no storage or original container ownership.



extern "C" {
extern const float lbl_805634A4,lbl_805634A8,lbl_805634C4,lbl_805634EC,lbl_80563504,lbl_80563508,lbl_80563514,lbl_80563534,lbl_8056354C,lbl_80563550,lbl_80563554,lbl_80563558,lbl_8056355C;
const char* fn_8022DC68(PaletteListTypedNew*,int);
static inline unsigned int PaletteGrayColorObservedNew(int r,int g,int b,int a){return((unsigned int)(unsigned char)a<<24)|((unsigned int)(unsigned char)r<<16)|((unsigned int)(unsigned char)g<<8)|(unsigned char)b;}

}

extern "C" {void UpdateRollingRows(UIWidget*);
static inline double PaletteAbs391(double value){return __fabs(value);}
static inline float PaletteFractionObservedNew(float current,float low,float high){float extent=high-low;float offset=current-low;return(float)PaletteAbs391(offset)/(float)PaletteAbs391(extent);}
}
static inline void PaletteFillCenters391(float* out,float origin,float height){out[0]=origin+(4.0f)*height;out[1]=origin+(3.0f)*height;out[2]=origin+(2.0f)*height;out[3]=origin+height;out[4]=origin;out[5]=origin-height;out[6]=origin-(2.0f)*height;out[7]=origin-(3.0f)*height;out[8]=origin-(4.0f)*height;}



typedef struct TimedImageFields {char base[0x244];float x,y,width,height;int textureHandle;float blendDuration,lastUpdateTime;UIContext* pose;unsigned char blendIncreasing;char unknown265[3];float blend,rotationAngle;unsigned char rotateBackward;} TimedImageFields;
static inline void TransformTimedImageVector(const UIContext* pose,const RotationVec* transformInput,RotationVec* out){ChoiceTransformVectorNew(&pose->xf.basis,transformInput,out);}
extern const float lbl_805634FC,lbl_80563560;
struct TimedImageInputVector:RotationVec{inline TimedImageInputVector(int screenWidth,int screenHeight){z=(0.0f);x=(float)-screenWidth/2.0f;y=(float)-screenHeight/2.0f;} inline void SetZYX(float zValue,float yValue,float xValue){z=zValue;x=xValue;y=yValue;}};typedef char TimedImageInputVectorSize12[sizeof(TimedImageInputVector)==12?1:-1];

void DrawTabFrame(gArtSet*,float,float,float,float);
void UpdateViewportDimensions(UIWidget*,float);
}
extern "C" {double sin(double);}
struct ModelFitMatrixNew {RotationMatrix basis;RotationVec translation;};
struct ModelFitAssetNew {void* dispatch;int resource;ModelFitMatrixNew matrix;float angle,speed;};
struct ModelAxisRangeNew {
 float minimum, maximum;
 inline float Span() const { return maximum - minimum; }
};
struct ModelFitBoundsNew {
 ModelAxisRangeNew x, y, z;
 inline float RadiusNew() const;
};
extern "C" {ModelFitMatrixNew* GetCameraMatrix();void GetModelBox(int,ModelFitBoundsNew*);void GetProjectionParams(float*,float*,float*,float*);double sqrt(double);double atan(double);
}
// Linear interpolation between two bounds (bounds by const reference).
static inline float ModelFitCenterLerpNew(const float& minimum,const float& maximum,float fraction)
{
    float span=maximum-minimum;
    return minimum+span*fraction;
}
static inline float ModelDot3(float ax,float bx,float ay,float by,float az,float bz){return ax*bx+ay*by+az*bz;}
static inline void ModelFitTransformNew(RotationVec* out,const ModelFitMatrixNew* mm,const RotationVec* v){
 const float (*mrow)[3]=mm->basis.m;
 if(out==v){
  float x=ModelDot3(v->x,mrow[0][0],v->y,mrow[1][0],v->z,mrow[2][0]);
  float y=ModelDot3(v->x,mrow[0][1],v->y,mrow[1][1],v->z,mrow[2][1]);
  float z=ModelDot3(v->x,mrow[0][2],v->y,mrow[1][2],v->z,mrow[2][2]);
  out->x=x;out->y=y;out->z=z;
 }else{
  out->x=ModelDot3(v->x,mrow[0][0],v->y,mrow[1][0],v->z,mrow[2][0]);
  out->y=ModelDot3(v->x,mrow[0][1],v->y,mrow[1][1],v->z,mrow[2][1]);
  out->z=ModelDot3(v->x,mrow[0][2],v->y,mrow[1][2],v->z,mrow[2][2]);
 }
}
inline float ModelFitBoundsNew::RadiusNew() const {
 float dy = y.Span();
 float dx = x.Span();
 float dz = z.Span();
 float xx = dx * dx;
 float yy = dy * dy;
 float zz = dz * dz;
 return 0.5f * (float)sqrt(zz + (xx + yy));
}

extern "C" {
}
extern "C" {

extern MenuItem lbl_80490920;
}


struct ProviderDrawMetrics {char unknown[0x70];float margin;};
extern "C" {
extern ProviderDrawMetrics* gCurrentUnits;extern float __float_epsilon[];extern const float lbl_80563508,lbl_8056350C,lbl_805634C8;
int GetStyleMargin(int,int,int);float GetStyledTextWidth(int,const char*);int fn_8022AA84(int);
}
static inline float ObservedAbsDecision(float value){return (float)__fabs(value);}
extern "C" {
}

struct EditorDispatch {virtual ~EditorDispatch();virtual void Slot0c();virtual void Slot10();virtual void Slot14();virtual void Slot18();virtual void Slot1c(int,int);virtual void Slot20();virtual void Slot24();virtual void Slot28();virtual void Slot2c();virtual void Slot30();virtual void Slot34();virtual void Slot38();virtual void Slot3c();virtual void Slot40();virtual void Slot44();virtual void Slot48();virtual void Slot4c();virtual void Slot50();virtual void Slot54();virtual void Slot58();virtual void Slot5c();virtual void Slot60();virtual void Slot64(int);virtual void Slot68();virtual void Slot6c();virtual void Slot70();virtual void Slot74(int,void*);virtual int Slot78();virtual void Slot7c();virtual void Slot80();virtual int Slot84();virtual const char* Slot88();};

struct TextEntryPrefix {char base[0x244];int state,capacity,stride,cursor;char unknown254[0x800];char* buffer;int font;void* first;void* second;};
typedef char TextEntryPrefixSize[(sizeof(TextEntryPrefix)==0xa64)?1:-1];
extern "C" {

void SetCanvasClip(void*,int,int,int,int);void fn_80228DC4(ObservedClipPrefix*,void*,int,int,int,int);
void CalculateTextCursorPosition(int,const char*,int,int*,int*);void DrawCanvasLine(int,int,int,int,int);void ResetCanvasClip(void*);
int FindNearestCharacterIndex(int,const char*,int,int);extern const u32 lbl_8055FBF8;
}

struct PointerEventDispatch {virtual ~PointerEventDispatch();virtual void Slot0c();virtual void Slot10();virtual void Slot14();virtual void Slot18();virtual void Slot1c(int,int);virtual void Slot20();virtual void Slot24();virtual void Slot28();virtual void Slot2c();virtual void Slot30();virtual void Slot34();virtual void Slot38();virtual void Slot3c(int,int);virtual void Slot40();virtual void Slot44();virtual void Slot48();virtual void Slot4c();virtual void Slot50();virtual void Slot54();virtual void Slot58();virtual void Slot5c();virtual void Slot60();virtual void Slot64();virtual void Slot68();virtual void Slot6c();virtual void Slot70();virtual void Slot74(int,void*);virtual int Slot78();virtual void Slot7c();virtual void Slot80();virtual int Slot84();virtual const char* Slot88();};

struct LeafByte24c {char base[0x24c];unsigned char value;};
struct LeafStoredValue {char base[0x254];int* destination;int value;};
struct LeafActivity {char base[0x244];unsigned char active;char padding[3];float elapsed;};
struct LeafChildDispatch {virtual ~LeafChildDispatch();virtual void Slot0c();virtual void Slot10();virtual void Slot14();virtual int HitTest(int,int,int,int);};
struct LeafChildPrefix {char base[0x244];LeafChildDispatch* child;int first,second;};
struct LeafResource250 {char base[0x250];void* resource;};
extern "C" {
void DrawWholeModel(int,void*);
}


struct AdapterTarget {virtual ~AdapterTarget();virtual void Name(const char*);virtual int Enter();virtual void Slot14();virtual int Leave();virtual void Draw();virtual int Flags();virtual int State();};
struct AdapterPrefix {char base[0x244];const char* name;char lastName[32];AdapterTarget* target;unsigned char owned;char padding[3];int left,top,right,bottom;};
typedef char AdapterPrefixSize[(sizeof(AdapterPrefix)==0x280)?1:-1];
extern "C" {
void* memset(void*,int,unsigned long);int strcasecmp(const char*,const char*);
void UpdateViewportDimensions(UIWidget*,float);
void ClearRenderScreen(int);
}


// Measured ABI prefix views for independent remaining widget methods.
struct Bound2a8 {char base[0x2a8];int* focus;int token;};
struct Bound274 {char base[0x274];int* focus;int token;};
struct Bound258 {char base[0x258];int* focus;int token;};
struct Bound27c {char base[0x27c];int* focus;int token;};
struct Bound264 {char base[0x258];int(*callback)(void*);void* context;int token;int* focus;};
struct SelectionPrefix {char base[0x2c8];int count;int* selected;unsigned char available[33];char padding2f1[3];float widths[33];int icons[33];GTextFont* resource;float period,scale,speed,first,second,pulse;char gap418[4];unsigned char locked;};
typedef char SelectionPulseOffset[(sizeof(SelectionPrefix)==0x420)?1:-1];
struct PrefixFlag248 {char base[0x248];unsigned char value;};
struct PrefixFlag250 {char base[0x250];unsigned char value;};
struct PrefixFlag258 {char base[0x258];unsigned char value;};
struct RenderPrefix {char base[0x244];float x,y,w,h;void* resource;};
struct TweenPrefix {char base[0x24c];int selected;char gap250[12];float blend;char gap260[4];int* state;};

// RichCaptionPrefix supplies the same text/font fields to the legacy bitmap draw callback.
extern "C" {

void GetBindingText(char*,int,Binding*);void BlitCanvasToScreen(gxCanvas*,int,int);void fn_802ECFEC(void*);void RenderMovieInfo(void*,float,float,float,float);
void UnlockSelectionPrefix(UIWidget*);
void MarkParentWidgetDirty(WidgetFragment* self);
void fn_80221EA0(WidgetFragment* self,int key,void* value,int size);
void LockSelectionPrefix(UIWidget* self);
void UnlockSelectionPrefix(UIWidget* self);
int GetSelectionCount(UIWidget* self);
int GetSelectionGroup(UIWidget* self,int index);
}


struct FormatTarget {virtual ~FormatTarget();virtual void Slot0c();virtual void Format(char*,int);virtual int Increase();virtual int Decrease();};
struct FormatPrefix {char base[0x254];char text[80];FormatTarget* target;int* focus;int token;};
struct DirectionPrefix {char base[0x254];FormatTarget* target;int direction;};
struct FloatFormatPrefix {char base[0x254];float scale,bias;float* value;const char* format;char text[1];};
struct SelectionColorPrefix {char base[0x2cc];int* selected;unsigned char flags[0x44];char gap314[0x100];float pulse;char gap418[4];unsigned char locked;};
extern "C" {

int sprintf(char*,const char*,...);void ResetMenuCursor(void*);
void UpdateFloatWidgetText(UILabel* self);
void RefreshSpinCtlText(UILabel* self);
void UpdateFormatWidgetText(UILabel* self);
u32 GetSelectionColor(UIWidget* self,int index);
}


struct CaptionBufferPrefix {char base[0x254];const char* label;char gap258[16];char text[1];};
struct OptionalResourcePrefix {char base[0x244];int resource;char gap248[16];void* optional;};
struct BindingFieldPrefix {char base[0x254];char buffer[24];int parameter;Binding* value;};
struct HitAreaPrefix {char base[0x264];int x,y,width,height;};
extern "C" {

int strcmp(const char*,const char*);
int CheckHitAreaBounds(UIWidget* self,int x,int y);
}

extern "C" {
int IsKeyDown(int);
}


extern "C" {

}

struct TwoCleanupPrefix {char base[0x250];void* image;char gap254[12];UIContext* asset;};
struct ThreeCleanupPrefix {char base[0x280];void* image;UIContext* assetFirst;UIContext* assetSecond;};
struct TimedFocusPrefix {char base[0x24c];float stamp;char gap250[4];int token;int* focus;char gap25c[4];unsigned char active,inactive;char gap262[6];float value,previous;};
extern "C" {
void FreeMovieInfo(void*);
}

struct PairImage248 {char base[0x248];void* first;void* second;};
struct PairImage25c {char base[0x25c];void* first;void* second;};
struct ArtImage244Prefix {char base[0x244];gArtSet* image;};
struct GXAssetImage244Prefix {char base[0x244];void* image;UIContext* asset;};
struct SceneResourcePrefix {char base[0x244];gArtSet* model;float x,y,height,width;int frame;UIContext* asset;unsigned char owned;};
struct ResourceHandlePrefix {char base[0x254];int handle;char gap258[8];UIContext* asset;};
struct TripleResourcePrefix {char base[0x250];GTextFont* resource;gArtSet* first;gArtSet* second;};
struct RichCaptionPrefix {char base[0x244];const char* label;char text[256];BitmapFont* renderer;};
struct SliderRangePrefix {char base[0x244];int* value;char gap248[8];int minimum,maximum;unsigned char dragging;};
struct MenuRecord {char base[0x20];void* context;int(*callback)(void*);};
struct MenuRowPrefix {void* handle;char rest[32];};
struct MenuSelectionPrefix {char base[0x244];MenuRowPrefix* rows;unsigned char active;char pad249[3];int row,column;};
extern "C" {

void gxForgetTexture(int);void mrModelUnload(int);int ResourceExists(const char*);int mrModelLoad(const char*,int,int);MenuRecord* fn_8022D97C(void*,int);
}

struct KeyDetect {char label[24];Binding* binding;};
typedef char KeyDetectSize28[sizeof(KeyDetect)==28?1:-1];
struct DelegatePaintDispatch {virtual ~DelegatePaintDispatch();virtual void Paint(int,int,int,int,int,const char*);};
struct DelegatePaintPrefix {char base[0x244];DelegatePaintDispatch* child;int first,second,third;};
struct ResourceDescriptorPrefix {int zero,token,x,y,kind,width,height;float point;char text[0x64];int extra84,extra88,extra8c,extra90,extra94,extra98,extra9c,extraa0,extraa4;};
extern "C" {
extern KeyDetect gKeyDetect;
void InitializeJoyStatus(int);int FindValidInputBinding(Binding*);void ClearKeyQueue();void DebugPrint(const char*,...);
int UpdateKeyDetect(int* result);
void DrawTabBox(gArtSet* self,float x,float y,float width,float height);
}

struct SelectNavigationPrefix {char base[0x2c8];int count;int* selected;unsigned char available[1];};

struct ImageAlphaPrefix {char base[0x244];float x,y;char gap24c[4];void* image;float width,height,blend;UIContext* asset;};
struct RollingRow {float current,previous,target;};
struct RollingRowsCount {char base[8];int count;};
struct RollingRowsPrefix {char base[0x244];RollingRowsCount* list;char gap248[20];float speed,period,upper,lower;char gap26c[12];RollingRow* rows;};
struct SelectionActionDispatch {virtual ~SelectionActionDispatch();virtual void Slot0c();virtual void Slot10();virtual void Slot14();virtual void Slot18();virtual int State();};
struct SelectionActionPrefix {char base[0x244];SelectionActionDispatch* child;char gap248[24];int token;int* focus;};
extern "C" {

struct SelectBooleanNavigationRelativeNew {char base[0x2c8];int count;int* selected;bool available[33];};
// Observed 33-slot navigation prefix. The local bounds array keeps the original position/count lifetimes.
// The forward byte sum preserves PPC32 operand order; pointer-preserving alternative is retained for port work.
typedef char NavigationNextAddressWordCheckNew[(sizeof(void*)==sizeof(unsigned int))?1:-1];
void fn_802235B4(UIWidget* self);
struct NavigationPreviousNew {char prefix[0x2c8];int count;int* selected;unsigned char available[33];};
// Observed navigation prefix only; the forward-wrap byte-address sum retains the original 32-bit operand order.
// A pointer-preserving counterpart differs by one commuted add and is saved for the later PC port.
typedef char NavigationPreviousAddressWordCheckNew[(sizeof(void*)==sizeof(u32))?1:-1];
void UpdateNavigationSelection(UIWidget* self);
void ScrollRollingRows(UIWidget* self,int delta);
}


struct AssetRotationPrefix {char base[0x25c];UIContext* matrix;unsigned char owned;};
struct AssetFormatPrefix {char base[0x244];int first;GTextFont* resource;char gap24c[13];char text[64];unsigned char owned;char gap29a[2];UIContext* asset;};
extern "C" {
extern const float lbl_805634F8;extern const char lbl_8055B88C[4];
void GamePanic(const char*,...);
void InitTextBoxRotation(UIWidget*,float,float,float);
void SetAssetRotation(UIWidget*,float,float,float);
void DrawTabBoxBackground(float x,float y,float width,float height);

}

struct SourceResourcePrefix {char base[0x244];int kind;union {void* resource;GTextFont* font;};char gap24c[12];const char* name;char cached[32];};
typedef UIContext FullDrawStatePrefix;
typedef char DrawContextSize60_Normal392[sizeof(FullDrawStatePrefix)==60?1:-1];
struct FocusPaintPrefix {
 char base[0x244]; // 0x000..0x243: observed widget prefix
 DelegatePaintDispatch* child; // 0x244
 int first,second,third; // 0x248, 0x24C, 0x250: forwarded paint parameters
 int* focus; // 0x254
 int token; // 0x258
};
struct FullFormatDispatch {virtual ~FullFormatDispatch();virtual void Bind(void**,int*);virtual void Format(char*,int);virtual int Increase();virtual int Decrease();virtual int CanNext();virtual int CanPrevious();virtual float Value();};
struct ExtendedFormatPrefix {char base[0x254];char text[80];FullFormatDispatch* target;int* focus;int token,left,right,lineY;};
extern "C" {
int strncasecmp(const char*,const char*,unsigned long);

}

struct ExtendedLabeledFormatPrefix {char base[0x254];char text[80];FullFormatDispatch* target;int* focus;int token,left,right,lineY,labelLeft,labelRight,font;const char* label;int side;bool showArrows;};
extern "C" {
int CalculateStyleTextWidth(int,const char*);
}

struct GaugeValuePrefix {char base[0x248];FullFormatDispatch* target;void* background;void* marker;int inset;};
extern "C" {
void MoveMenuHorizontalBack(void*);void MoveMenuHorizontal(void*);void MoveMenuVertical(void*);void MoveMenuVerticalBack(void*);extern const float lbl_80563500;
}

struct SelectResourcePrefix {char base[0x3fc];GTextFont* resource;};
struct RenderRequestPrefix {char base[0x244];float x,y,w,h;void* resource;const char* name;bool notify;char pad25d[3];int(*callback)(void*);void* context;};
struct ImageDescriptorPrefix {char base[0x244];float x,y;int value;void* image;float width,height,alpha;UIContext* asset;void* context;};
extern "C" {
void* OpenMoviePlayInfo(const char*,int);int fn_802ED040(void*);int fn_802ECF90(void*,const char*);
}

struct ToggleImagePrefix {char base[0x244];int frame,mode;float elapsed;void* context;int token;int* focus;int(*callback)(void*);bool active,pressed;char gap262[2];int speed;float alpha,blend,x,y,width,height;void* image;UIContext* asset;UIContext* scope;};
extern "C" {

void fn_80228E80(ObservedClipPrefix* context,void* image,int x,int y,int height,int);
}

struct SliderFullPrefix {char base[0x244];int* value;void* background;void* marker;int minimum,maximum;bool dragging;char gap259[3];int* focus;int token;};
extern "C" {
extern const float lbl_805634E0;
void fn_80228DC4(ObservedClipPrefix* context,void* image,int x,int y,int width,int);
}

struct MultiValuePrefix {char base[0x244];void* value;void* first;void* second;bool dragging;char gap251[3];int direction;};
struct ThreeResourcePrefix {char base[0x244];bool flag;char gap245[3];void* first;void* second;GTextFont* resource;gArtSet* image;gArtSet* overlay;};
extern "C" {

}


struct PageTextPrefix {
 char base[0x244]; // 0x000..0x243: observed widget prefix
 int font; // 0x244: resource handle
 char gap248[8]; // 0x248..0x24F: unknown fields, no fill or ownership claim
 int rowHeight; // 0x250
 UITable* list; // 0x254
 void* image; // 0x258: observed zero initialization; complete resource type open
 int column,iconOffset; // 0x25C, 0x260
};
struct DropdownRowPrefix {RowListPrefix list;int width,height;};
struct FloatSliderPrefix {char base[0x244];bool dragging;char gap245[3];float minimum,maximum;float* value;int rate;bool negative;char gap259[3];void* background;void* marker;int oldX,oldY,oldWidth,oldHeight;int* focus;int token;};
extern "C" {
void DrawCanvasText(int,int,const char*,int);extern const char lbl_8055B878[4],lbl_8055B884[7];extern const float lbl_805634FC;
void InitColumnWidget(UIWidget*,int,int,UITable*,int,const char*,int,int,int,int,int,int,int);
static inline int InlineWidgetAbsolute(int value){return value<0?-value:value;}
}

extern "C" {
}

struct MenuTablePrefix {MenuRowPrefix rows[8];int count;};
struct RollingActionList {char base[0x14];int(*callback)(void*);unsigned char vertical;};
struct RollingActionPrefix {char base[0x244];RollingActionList* list;char gap248[8];float stamp;char gap254[32];int direction;char gap278[4];int* focus;int token;};
struct CenteredImagePrefix {char base[0x244];void* image;UIContext* asset;float x,y,height,width;int value;};
extern "C" {



}

extern "C" {
}

struct RollingInterpolationPrefix {char base[0x244];RollingRowsCount* list;char gap248[8];float stamp;char gap254[12];float period,upper,lower;char gap26c[8];int direction;RollingRow* rows;};
static inline float InlineWidgetInterpolate(float first,float last,float position,float duration){return first+(position/duration)*(last-first);}
extern "C" {
extern const float lbl_80563548,lbl_8056353C,lbl_80563540;double sin(double);
void UpdateRollingRows(UIWidget* self);
}

struct ScrollbarPrefix {char base[0x244];void* view;void* track;void* marker;bool dragging;char gap251[3];int vertical;};
extern "C" {


}

extern "C" {
}

struct ResourceTextPrefix {char base[0x244];int context;GTextFont* resource;int style,flags;float scale;unsigned char localized;char text[64];bool owned;char gap29a[2];UIContext* asset;};
struct FormattedChoiceDescriptor {int unknown0,font,x,y,kind,width,height;float lineHeight;char name[0x64];int option84,option88,option8c,option90,option94,option98,option9c,optiona0,optiona4;};


extern "C" {
int RandomIntInRange(int,int,int);const char* GetLocalizedString(const char*);
}

struct UnsignedAssetPrefix {char base[0x244];void* context;GTextFont* resource;int mode;float scale,elapsed;};
extern "C" {
extern const float lbl_8056351C;

}


extern "C" {
}

struct RollingListData {char base[8];int count,index;};
struct RollingListFullPrefix {char base[0x244];RollingListData* list;GTextFont* resource;int count;float stamp,x,y,lineHeight,period,upper,lower,elapsed,nextStamp;int direction;RollingRow* rows;int* focus;int token;};
static inline int InlineIntegerMinimum(int value,int bound){if(value<bound)return value;return bound;}
static inline int InlineIntegerMaximum(int value,int bound){if(value>bound)return value;return bound;}
extern "C" { extern const float lbl_80563544;
}

// The default "def_ui_model" view a ModelWidget builds when its style names no model (class name unproven): spins a
// model about Y and fits it to the widget's rectangle. Every member is inline, so the copies follow the TU's code.
class ModelView : public MenuCustomView {  /* Class name unproven (allocation tag "def_ui_model"); vtable lbl_8033DCF8 */
public:
    ModelView(WidgetDesc* desc) {
        resource=-1;angle=(0.0f);speed=(0.0f);
        if(ResourceExists(desc->name))resource=mrModelLoad(desc->name,0,0);
        if(desc->field9c)speed=(6.2831855f)/(float)(u32)desc->field9c;
        float* m=(float*)&matrix;
        m[0]=(1.0f);m[1]=(0.0f);m[2]=(0.0f);m[3]=(0.0f);
        m[4]=(1.0f);m[5]=(0.0f);m[6]=(0.0f);m[7]=(0.0f);
        m[8]=(1.0f);m[9]=(0.0f);m[10]=(0.0f);m[11]=(0.0f);
    }
    virtual ~ModelView(void) {if(resource!=-1){mrModelUnload(resource);resource=-1;}}
    virtual void Load(const char* name) {if(resource!=-1){mrModelUnload(resource);resource=-1;}if(ResourceExists(name))resource=mrModelLoad(name,0,0);}
    virtual void Update(int x, int y, int width, int height, float delta) {

  if (resource != (-1))
  {
    angle += speed * delta;
    matrix = *GetCameraMatrix();
    RotationVec center;
    RotationMatrix tmp;
    Mat3FromEuler(&tmp, RVec3(0.0f, angle, 0.0f));
    Mat3Mul(&matrix.basis, &tmp, &matrix.basis);
    ModelFitBoundsNew bounds;
    GetModelBox(resource, &bounds);
    float radius = bounds.RadiusNew();
    float nearPlane;
    float unused;
    float horizontal;
    float vertical;
    GetProjectionParams(&horizontal, &nearPlane, &unused, &vertical);
    float minimum = radius / vertical;
    float sine = (float) sin((float) atan((horizontal * ((float) height)) / ((float) width)));
    float candidate = radius + (1.1f * nearPlane);
    float distance = radius / sine;
    distance = (distance > candidate) ? (distance) : (candidate);
    minimum = (minimum > distance) ? (minimum) : (distance);
    matrix.translation.z += minimum;
    center.z = ModelFitCenterLerpNew(bounds.z.minimum, bounds.z.maximum, 0.5f);
    center.y = ModelFitCenterLerpNew(bounds.y.minimum, bounds.y.maximum, 0.5f);
    center.x = ModelFitCenterLerpNew(bounds.x.minimum, bounds.x.maximum, 0.5f);
    ModelFitTransformNew(&center, &matrix, &center);
    matrix.translation.x -= center.x;
    matrix.translation.y -= center.y;
    matrix.translation.z -= center.z;
  }
}
    virtual void Draw(void) {if(resource!=-1)DrawWholeModel(resource,&matrix);}

    int resource;               // 0x4
    ModelFitMatrixNew matrix;   // 0x8
    float angle, speed;         // 0x38
};
extern "C" {
extern const float lbl_805634D8;
}

// Observed timed-image prefix: byte 0x264 is the fade direction, and 0x270 reverses angular motion.
struct TimedImage349 {char base[0x244];float x,y,width,height;int resource;float rate,stamp;UIContext* asset;bool increasing;char pad265[3];float first,second;bool reverse;};
extern "C" {
extern const float lbl_805634C8;
int LoadTextureByName(const char*,int);

}

struct EffectImage351 {char base[0x244];gArtSet* image;float x,y,height,width;int mode;UIContext* matrix;bool owned;};
extern "C" {
extern unsigned char lbl_8055EFBC;extern const char lbl_8055B8A4[3];
}

extern "C" {
extern const float lbl_80563514;
}

extern "C" {
extern const float lbl_805634EC;
void DrawTabFrame(gArtSet* image,float x,float y,float width,float height);
}

struct ResourceInit357 {char base[0x244];int kind;union {void* resource;GTextFont* fontResource;};int argument,style,flags;const char* name;char cache[32];float scale;bool flag;};
extern "C" {

void InitializeArtWidget(UIWidget* self,int kind,const char* name,int style,int argument,int flags,bool flag);
}

extern "C" {
}

extern "C" {
static inline float AddScroll358(float a,float b){return b+a;}
}

extern "C" {
static inline float SpinAngle359(int rate,float time){return time*(float)rate;}
}

extern "C" {
static inline float RotationScale360(float a,float b){return a*b;}
void SetAssetRotation(UIWidget* self,float x,float y,float z);
}

extern "C" {
void InitTextBoxRotation(UIWidget* self,float x,float y,float z);
}

extern "C" {extern const float lbl_805634E8;

}

extern "C" {

}

static inline int FocusSelected(FocusPaintPrefix* w){int on=0;if(w->focus&&*w->focus==w->token)on=1;return on;}
extern "C" {
}

extern "C" {
void InitColumnWidget(UIWidget* self,int width,int height,UITable* list,int column,const char* font,int flags,int value,int unused,int first,int second,int rowHeight,int third);
}

extern "C" {
}

extern "C" {
}

extern "C" {
typedef unsigned int GroupSearchWordNew;
typedef struct GroupSearchContextNew {char base[0x238];GroupSearchWordNew group;} GroupSearchContextNew;
typedef struct GroupSearchProxyNew {char base[0x14];GroupSearchContextNew* context;} GroupSearchProxyNew;
void GamePanic(const char*,...);
int GetControlGroup(GroupSearchProxyNew* self);

}

// Observed menu prefixes only; no complete object or table-storage ownership claim.
typedef struct MenuHitListNew {int unknown0,unknown4,count,version;} MenuHitListNew;
typedef struct MenuHitEntryNew {MenuHitListNew* list;char label[32];} MenuHitEntryNew;
typedef struct MenuHitTableNew {MenuHitEntryNew entries[8];int count;} MenuHitTableNew;
typedef struct MenuHitWidgetNew {void* vtable;int left,top,right,bottom,kind;unsigned char flag18,flag19,shown,enabled;char gap_1c[0x228];MenuHitTableNew* table;unsigned char active;char gap249[3];int row,column;} MenuHitWidgetNew;

extern "C" {
typedef char MenuHitTablePrefixSizeCheckNew[(sizeof(MenuHitTableNew)==292)?1:-1];
typedef char MenuHitWidgetPrefixSizeCheckNew[(sizeof(MenuHitWidgetNew)==0x254)?1:-1];
static inline int MenuBoundAddNew(int a,int b){return a+b;}

}

typedef struct MapViewportReceiverNew MapViewportReceiverNew;typedef struct MapRendererNew MapRendererNew;
typedef struct MapReceiverTableNew {void* prefix[30];int(*Width)(MapViewportReceiverNew*);} MapReceiverTableNew;
typedef struct MapRendererTableNew {void* prefix[5];void(*Draw)(MapRendererNew*,int,int,int,int,float);} MapRendererTableNew;
struct MapRendererNew {MapRendererTableNew* vtable;};
struct MapViewportReceiverNew {MapReceiverTableNew* vtable;int left,top,right,bottom,kind;unsigned char flag18,flag19,shown,enabled;char gap1c[0x24c];MapRendererNew* renderer;unsigned char owned;char gap26d[3];int x,y,width,height;};
struct MapRendererDispatchCppNew {virtual ~MapRendererDispatchCppNew();virtual void Slot0c();virtual void Slot10();virtual void Draw(int,int,int,int,float);};

extern "C" {
void UpdateViewportDimensions(UIWidget* source, float opacity);
}

typedef struct ImageFillPaintNew ImageFillPaintNew;typedef struct ImageFillPaintTableNew {void* prefix[30];int(*Width)(ImageFillPaintNew*);} ImageFillPaintTableNew;
struct ImageFillPaintNew {ImageFillPaintTableNew* vtable;int left,top,right,bottom,kind;char gap18[0x22c];int mode;union {void* image;GTextFont* font;};int* watched;int index;unsigned int color;const char* text;char gap25c[0x20];float scale;unsigned char nativeSize;};
typedef struct ImageFillGlobalNew {char gap0[0x70];float padding;} ImageFillGlobalNew;

extern "C" {
extern const float lbl_805634A8,lbl_805634C0,lbl_805634C4,lbl_805634C8,lbl_805634D8,lbl_805634DC,lbl_805634E0;extern const double lbl_805634D0;
float GetElapsedSeconds(void);double fmod(double,double);double sin(double);
// Shared UIDraw declarations use one consistent source contract.
// Remaining opaque graphics imports are bounded views, not recovered original headers.
}

static inline int ClampToExclusiveMaximum(const int& maximum,int value){
 int limit=maximum-1;
 return value>=limit?limit:value;
}
extern "C" {
}



extern "C" {extern const u32 gColorDarkGray,gColorWhite;

}



extern "C" {
void CopyClipBounds(ObservedClipPrefix* self,ObservedClipRect* out){// Read the complete signed rectangle before writing potentially overlapping output.
 int snapshot[4]={0,0,0,0};snapshot[0]=self->bounds.left;snapshot[1]=self->bounds.top;snapshot[2]=self->bounds.right;snapshot[3]=self->bounds.bottom;out->left=snapshot[0];out->top=snapshot[1];out->right=snapshot[2];out->bottom=snapshot[3];}
void SetBoundsFromRect(ObservedClipPrefix* self,const ObservedClipRect* in){self->bounds=*in;
}
void ClampBoundsToRegion(ObservedClipPrefix* self,int left,int top,int right,int bottom){
 if(self->bounds.left>left)left=self->bounds.left;self->bounds.left=left;
 if(self->bounds.top>top)top=self->bounds.top;self->bounds.top=top;
 if(self->bounds.right<right)right=self->bounds.right;self->bounds.right=right;
 if(self->bounds.bottom<bottom)bottom=self->bounds.bottom;self->bounds.bottom=bottom;
}
UIWidget::UIWidget(int l,int t,int r,int b,int k){
 InitializeWidgetFragment(this,l,t,r,b,k);
 style=fn_8021525C();stylePtr=0;
}
UIWidget::UIWidget(WidgetDesc* desc){
 InitializeWidgetFragment(this,desc->x,desc->y,desc->x+desc->dx,desc->y+desc->dy,desc->kind);
 style=fn_8021525C();stylePtr=0;
}
void InitializeWidgetFragment(UIWidget* self,int left,int top,int right,int bottom,int kind){
 self->flag1a=1;self->enabled=1;self->fadeIn=(-1.0f);self->fadeOut=(-1.0f);
 self->speedIn=(1.0f);self->speedOut=(1.0f);self->dirty=1;self->group=0;self->flag18=0;self->propertyCount=0;
 self->left=left;self->right=right;self->top=top;self->bottom=bottom;self->kind=kind;self->flag19=0;self->window=0;
}
void UpdateWidgetFadeAnimation(UIWidget* self){
 if(self->flag1a){if(self->fadeIn>=(0.0f)){self->fadeIn-=self->speedIn*GetUIFrameTime();if(self->fadeIn<=(0.01f)){WidgetHide(self);self->fadeIn=(-1.0f);}}}
 else self->fadeIn=(-1.0f);
 if(!self->flag1a){if(self->fadeOut>=(0.0f)){self->fadeOut-=self->speedOut*GetUIFrameTime();if(self->fadeOut<=(0.01f)){WidgetShow(self);self->fadeOut=(-1.0f);}}}
 else self->fadeOut=(-1.0f);
}
UIWidget::~UIWidget(void){
 for(int i=0;i<propertyCount;i++)operator delete[](properties[i].buffer);
}
void UIWidget::Slot1C(int x,int y){
 int r=x+Slot78();
 int b=y+(bottom-top);left=x;right=r;top=y;bottom=b;
}
void UIWidget::Slot20(int x, int y) {
 Slot1C(left+x,top+y);}
void SetWidgetSize(UIWidget* self,int width,int height){self->right=self->left+width;self->bottom=self->top+height;}
void UIWidget::Slot24(void*) {}
int UIWidget::Slot64(int) {return 0;}
void UIWidget::Slot7C(void){
 int bytes;void* value;void* previous;for(int i=0;i<propertyCount;i++){
  bytes=properties[i].bytes;previous=properties[i].buffer;value=properties[i].value;
  if(memcmp(value,previous,bytes)!=0){memcpy(previous,value,bytes);Slot74(properties[i].key,properties[i].value);}
 }UpdateWidgetFadeAnimation(this);
}
void UIWidget::Slot80(void) {
 UpdateWidgetFadeAnimation(this);}
void FadeInWidget(UIWidget* self,float duration){
 if(duration<(0.1f)){WidgetShow(self);return;}
 if(!self->flag1a&&self->fadeOut<(-0.1f)){self->fadeOut=(1.0f);duration=duration>(0.1f)?duration:(0.1f);self->speedOut=(1.0f)/duration;}
 self->fadeIn=(-1.0f);
}
void AnimateWidgetFadeOut(UIWidget* self,float duration){
 if(duration<(0.1f)){WidgetHide(self);return;}
 if(self->flag1a&&self->fadeIn<(-0.1f)){self->fadeIn=(1.0f);duration=duration>(0.1f)?duration:(0.1f);self->speedIn=(1.0f)/duration;}
 self->fadeOut=(-1.0f);
}
int AddWidgetNotify(UIWidget* self,int key,void* value,int bytes){
 void* previous=operator new[](bytes,"WidgetNotify::old_data");
 self->properties[self->propertyCount].key=key;self->properties[self->propertyCount].value=value;
 self->properties[self->propertyCount].bytes=bytes;self->properties[self->propertyCount].buffer=previous;
 memcpy(previous,value,bytes);return self->propertyCount++;
}
// NOTE (legitimate source: invented name and body, linker-stripped in retail): retail keeps this message in .data right after "WidgetNotify::old_data" but no code reads it;
// a never-called global function keeps its literal in creation order (the linker strips its code; helper name and body unproven).
void WidgetNotifyRemoveUnknown(void) { GamePanic("Widget: Removing unknown notification"); }

void fn_802194F4(UIWidget* self){FocusNextWidget(self->window);}
void ClearWidgetWindowFocus(UIWidget* self){UpdateWindowFocus(self->window,0);}
void FocusPrevFromWidget(UIWidget* self){FocusPrevWidget(self->window);}
void UIDragArea::Slot3C(int x, int y) {
 WidgetWindowOffsetPrefix* fields=(WidgetWindowOffsetPrefix*)this;
 InlineOffsetSet(fields,-x,-y);
}
void UIDragArea::Slot4C(int x, int y) {

 WindowOffsetPrefix* window=(WindowOffsetPrefix*)this->window;
 if(enabled){int dx=(int)((unsigned int)offsetX+(unsigned int)x);int dy=(int)((unsigned int)offsetY+(unsigned int)y);int wx=window->x;int wy=window->y;window->x=(int)((unsigned int)dx+(unsigned int)wx);window->y=(int)((unsigned int)wy+(unsigned int)dy);}
}
UILabel::UILabel(int x,int y,int width,int height,int dx,int dy) : UIWidget(x,y,x+dx,y+dy,width) {
 textX=0;textY=0;textWidth=width;textStyle=height;
}
void UILabel::Slot24(void* context) {
 SetCurrentCanvas(reinterpret_cast<gxCanvas*>(context));int frame=Slot84();const char* text=Slot88();
 DrawStyledTextWithEffects(textStyle,textX,textY,text,frame);
}
int UILabel::Slot84(void){return 0;}
void UILabel::Slot28(void) {
 const char* text;int frame,height,x,y;
 y=top;x=left;height=bottom-y;frame=Slot84();text=Slot88();int width=Slot78();
 DrawStyledText(textStyle,textX+x,textY+y,textWidth,width,height,text,frame,0,(1.0f));
}
void UpdateWidgetBounds(UILabel* self){
 int left,top,right,bottom;const char* text=self->Slot88();
 ConvertTextRect(self->textStyle,text,self->textX+self->left,self->textY+self->top,&left,&top,&right,&bottom);
 left=WidgetMinInt(left,self->left);int oldLeft=self->left;right=WidgetMaxInt(right,oldLeft+self->Slot78());
 top=WidgetMinInt(top,self->top);bottom=WidgetMaxInt(bottom,self->bottom);
 self->textX+=self->left-left;self->textY+=self->top-top;
 self->Slot1C(left,top);SetWidgetSize(self,right-left,bottom-top);
}
CheckBox::CheckBox(int x,int y,const char* text,unsigned char* flag,int height) : UILabel(x,y,0,height,0,0) {
 strcpy((char*)this+0x258,text);((FlagTextPrefix*)this)->flag=flag;
 AddWidgetNotify(this,0,flag,1);UpdateWidgetBounds(this);
}

int CheckBox::Slot64(int key){return UIWidget::Slot64(key);}
gText::gText(int x,int y,int width,UIImage* value,void* watched) : UIImageButton(x,y,width,0,0,value) {
 ((WidgetFragment*)this)->label=(const char*)watched;if(watched)AddWidgetNotify(this,0,watched,4);}
gText::~gText(void) {}
ArtWidget::ArtWidget(WidgetDesc* desc,const char* text,int value) : UIWidget(desc) {
 InitializeArtWidget(this,desc->flags,text,desc->field9c,value,desc->fielda0,desc->fielda4!=0);}
void InitializeArtWidget(UIWidget* self,int kind,const char* name,int style,int argument,int flags,bool flag){
 ResourceInit357* f=(ResourceInit357*)self;f->argument=argument;f->name=name;f->flags=flags;f->style=style;f->kind=kind;
 SafeStrCopy(f->cache,name,32);
 f->flag=flag;f->fontResource=0;f->scale=(1.0f);
 const char* font=0;if(kind!=6&&kind!=3)font=(const char*)argument;
 float sharedScale,sharedWidth;switch(kind){
 case 0:case 1:case 7:break;
 case 4:if(font){f->fontResource=gTextGetFont(font);int height=GetGTextFontHeight(f->fontResource);height=height<1?1:height;sharedWidth=(float)self->Slot78()/(float)height;float width=CalculateTextWidth(f->fontResource,name,(1.0f));width=width>(1.0f)?width:(1.0f);float other=(float)(self->bottom-self->top)/width;f->scale=sharedWidth<other?sharedWidth:other;}break;
 case 2:if(font){f->fontResource=gTextGetFont(font);int h=GetGTextFontHeight(f->fontResource);float height=(float)(self->bottom-self->top);h=h<1?1:h;float scale=height/(float)h;float width=CalculateTextWidth(f->fontResource,name,(1.0f));sharedWidth=(1.0f);if(width>sharedWidth)sharedWidth=width;float other=(float)self->Slot78()/sharedWidth;f->scale=scale<other?scale:other;}break;
 case 9:f->resource=gArtGet(name);break;
 case 3:case 6:case 8:f->resource=gArtGet(name);if(argument)AddWidgetNotify(self,0,(void*)argument,4);break;
 case 5:if(font){f->fontResource=gTextGetFont(font);int h=GetGTextFontHeight(f->fontResource);float height=(float)(self->bottom-self->top);h=h<1?1:h;float scale=height/(float)h;float width=CalculateTextWidth(f->fontResource,name,(1.0f));sharedWidth=(1.0f);if(width>sharedWidth)sharedWidth=width;float other=(float)self->Slot78()/sharedWidth;f->scale=scale<other?scale:other;}break;
 default:GamePanic("ArtWidget: unknown type %d",kind);break;
 }
}
ArtWidget::~ArtWidget(void) {SourceResourcePrefix* f=(SourceResourcePrefix*)this;switch(f->kind){case 3:case 6:case 8:case 9:if(f->resource)gArtForget(static_cast<gArtSet*>(f->resource));break;case 2:case 4:case 5:if(f->font)ReleaseGTextFont(f->font);break;}f->resource=0;}
void ArtWidget::Slot7C(void) {UIWidget::Slot7C();SourceResourcePrefix* f=(SourceResourcePrefix*)this;switch(f->kind){case 3:case 6:case 8:case 9:if(strncasecmp(f->cached,f->name,31)!=0){if(f->resource)gArtForget(static_cast<gArtSet*>(f->resource));f->resource=gArtGet(f->name);const char* source=f->name;int remaining=32;char* destination=f->cached;while((*destination++=*source++)!=0){if(--remaining<=0){destination[-1]=0;break;}}}break;}}
void ArtWidget::Slot28(void) {ImageFillPaintNew* fields=(ImageFillPaintNew*)this;
    float x;
    float y;
    int mode;
    GTextFont *shaderImage;
    GTextFont *stretchImage;
    GTextFont *gradientImage;
    int frameCount;
    int solidFlags;
    int pulseFrame;
    int imageFrame;
    int *pulseWatch;
    int *imageWatch;
    int solidHeight;
    gArtSet* borderImage;
    gArtSet* pulseImage;
    gArtSet* image;
    float time;
    float borderWidth;
    float nativeHeight;
    float zero;
    float borderHeight;
    float pulseSpan;
    float extra;
    float borderX;
    float leftCapWidth;

    time = GetElapsedSeconds();
    zero = (0.0f);
    x = zero;
    y = zero;
    CalculateScreenPosition(&x, &y, fields->left, fields->top);
    mode = fields->mode;
    {
        switch (mode) {
        case 0:
        case 1:
            solidFlags = 2;
            if (mode == 0) {
                solidFlags = 1;
            }
            solidHeight = fields->bottom - fields->top;
            DrawScrollingRect( x,fields->color, solidFlags | 8, y - (float) solidHeight, zero, (float) Slot78(), (float) solidHeight, (float) fields->index, time, (60.0f));
            return;
        case 9:
            borderImage = static_cast<gArtSet*>(fields->image);
            if (borderImage != 0) {
                borderWidth = ((ImageFillGlobalNew*)gCurrentUnits)->padding + (float) Slot78();
                borderX = x - (borderWidth / 2.0f);
                x = borderX;
                borderHeight = (float) (fields->bottom - fields->top);
                DrawArtPictureRect(borderImage, borderX, y, zero, borderWidth, borderHeight, 0, -1U);
                frameCount = CountArtSetPictures(borderImage);
                if (frameCount >= 2) {
                    leftCapWidth = GetPictureWidth(borderImage, 1);
                    DrawArtPictureRect(borderImage, x - leftCapWidth, y, zero, leftCapWidth, borderHeight, 1, -1U);
                }
                if (frameCount >= 3) {
                    DrawArtPictureRect(borderImage, x + borderWidth, y, zero, GetPictureWidth(borderImage, 2), borderHeight, 2, -1U);
                    return;
                }
            }
            break;
        case 8:
            pulseImage = static_cast<gArtSet*>(fields->image);
            if (pulseImage != 0) {
                pulseWatch = fields->watched;
                if (pulseWatch != 0) {
                    pulseFrame = *pulseWatch;
                } else {
                    pulseFrame = fields->index;
                }
                if (pulseFrame % 2 == 0) {
                    pulseSpan = (10.0f);
                    double phase = fmod(GetElapsedSeconds(), 1.0);
                    extra = (pulseSpan * ((0.5f) + ((0.5f) * (float) sin((double) ((6.2831855f) * (float) phase))))) - (pulseSpan / 2.0f);

                    DrawArtPictureRect(pulseImage, x - (0.5f)*extra, y + (0.5f)*extra, (0.0f), extra + (float) Slot78(), extra + (float) (fields->bottom - fields->top), pulseFrame, -1U);
                    return;
                }
                DrawArtPictureRect(pulseImage, x, y, (0.0f), (float) Slot78(), (float) (fields->bottom - fields->top), pulseFrame, -1U);
                return;
            }
            break;
        case 3:
        case 6:
            image = static_cast<gArtSet*>(fields->image);
            if (image != 0) {
                imageWatch = fields->watched;
                if (imageWatch != 0) {
                    imageFrame = *imageWatch;
                } else {
                    imageFrame = fields->index;
                }
                if ((int) fields->nativeSize != 0) {
                    nativeHeight = GetArtHeight(image, imageFrame);
                    DrawArtPictureRect(image, x, y, (0.0f), GetPictureWidth(image, imageFrame), nativeHeight, imageFrame, -1U);
                    return;
                }
                DrawArtPictureRect(image, x, y, (0.0f), (float) Slot78(), (float) (fields->bottom - fields->top), imageFrame, -1U);
                return;
            }
            break;
        case 2:
            shaderImage = fields->font;
            if (shaderImage != 0) {
                DrawTextScrollingX(fields->text, shaderImage, x, y, zero, fields->scale, fields->color, 9, (float) fields->index, time, (60.0f));
                return;
            }
            break;
        case 4:
            stretchImage = fields->font;
            if (stretchImage != 0) {
                DrawMarqueeText(fields->text, stretchImage, x, y, zero, fields->scale, fields->color, 0x41, (float) fields->index, time, (40.0f));
                return;
            }
            break;
        case 5:
            gradientImage = fields->font;
            if (gradientImage != 0) {
                DrawTextScrollingY(fields->text, gradientImage, x, y, zero, fields->scale, fields->color, 9, (float) fields->index, time, (5.0f));
                return;
            }
            break;
        case 7:
            DrawColoredQuad(fields->color, x, y, x + (float) Slot78(), y - (float) (fields->bottom - fields->top), zero);
            break;
        }
    }
}
BackWidget::BackWidget(const char* textureName,unsigned char a,unsigned char b,int option,float amount) : UIWidget(0,0,0,0,(int)amount) {
 BackgroundWidgetPrefix* fields=(BackgroundWidgetPrefix*)this;fields->textureName=textureName;fields->amount=amount;fields->flag250=a;fields->flag251=b;fields->option=option;fields->active=0;}
BackWidget::~BackWidget(void) {}
void BackWidget::Slot28(void) {
 BackgroundWidgetPrefix* fields=(BackgroundWidgetPrefix*)this;
 if(fields->active){UpdateBackgroundWidgets(fields->active);DrawBackgroundLayer(fields->active);}
}
void BackWidget::Slot0C(void) {
 BackgroundWidgetPrefix* fields=(BackgroundWidgetPrefix*)this;
 fields->flag250=1;fields->flag251=1;fields->amount=(30.0f);fields->option=1;
 fields->active=CreateBackgroundWithTexture(fields->textureName,1,1,1,(30.0f));
}
void BackWidget::Slot10(void) {BackgroundWidgetPrefix* fields=(BackgroundWidgetPrefix*)this;FreeBackground(fields->active);fields->active=0;}
RadioButton::RadioButton(int x,int y,int kind,void* watched,UIImage* child) : UIImageButton(x,y,0,0,0,child) {
 WatchedChildPrefix* fields=(WatchedChildPrefix*)this;fields->watched=watched;fields->kind=kind;
 if(watched)AddWidgetNotify(this,0,watched,4);}
int RadioButton::Slot64(int key) {return UIWidget::Slot64(key);}
TabButton::TabButton(int x,int y,int kind,void* watched,UIImage* child) : UIImageButton(x,y,0,0,0,child) {
this->watched=watched;value=kind;
 if(watched)AddWidgetNotify(this,0,watched,4);AddWidgetNotify(this,1,fn_80216708(),1);}
void TabButton::Slot0C(void) {
 Slot74(2,0);ResetMenuCursor(window);

 if(*(int*)watched==value)UpdateWindowFocus(window,this);
}
void TabButton::Slot74(int mode, void*) {

 if(*(int*)watched==value)ShowWindowGroup(window,value,mode==2?(0.0f):(0.3f));
 else HideWindowGroup(window,value,mode==2?(0.0f):(0.3f));
 Slot84();
}
int TabButton::Slot88(void) {
 unsigned char observed=*fn_80216708();int mode=0;if(observed)mode=2;
int selected=0;
 if(watched&&*(int*)watched==value)selected=1;
 return (selected!=0)|mode;
}
void TabButton::Slot28(void) {
    FocusPaintPrefix* self = (FocusPaintPrefix*)this;FullDrawStatePrefix state;const FullDrawStatePrefix* live=GetTopUIContext();state.xf=live->xf;state.alpha=live->alpha;state.unk34=live->unk34;state.scale=live->scale;int selected=FocusSelected(self);if(!*fn_80216708()&&!selected)state.alpha*=(0.3f);AppendNodeToUIList(&state);int height=((WidgetFragment*)self)->bottom-((WidgetFragment*)self)->top;self->child->Paint(self->first,self->second,self->third,((WidgetDispatch*)self)->Slot78(),height,((WidgetDispatch*)self)->Slot88());PopUIContext();}
int UIImageButton::Slot88(void) {return 0;}
int TabButton::Slot64(int key) {if(*fn_80216708()){switch(key){case 0x126:FocusPrevWidget(window);return 1;case 0x128:FocusNextWidget(window);return 1;}}return UIWidget::Slot64(key);}
UIArrowButton::UIArrowButton(int x,int y,void* handle) : UIWidget(x,y,x+GetImageWidth(handle),y+GetImageHeight(handle),0) {
 TimedAnimationPrefix* fields=(TimedAnimationPrefix*)this;fields->handle=handle;fields->active=0;fields->elapsed=(0.0f);fields->period=(0.3f);
}
void UIArrowButton::Slot24(void* context) {
 SetCurrentCanvas(reinterpret_cast<gxCanvas*>(context));
 GetImagePictureCount(handle);int result=GetImagePictureCount(handle);
 if(result>0)GetImagePictureCount(handle);
}
void UIArrowButton::Slot28(void) {
int mode;
 if(flag18)mode=2+(active!=0);else mode=0;
 if(GetImagePictureCount(handle)==3&&mode==3)mode=1;
 if(GetImagePictureCount(handle)>0)mode%=GetImagePictureCount(handle);
 int x=left-gLayoutWidth/2;int y=gLayoutHeight/2-top;
 DrawImageFrame(handle,mode,(float)x,(float)y,(0.0f));
}
void UIArrowButton::Slot7C(void) {
 TimedAnimationPrefix* fields=(TimedAnimationPrefix*)this;
 if(fields->active&&flag18){
  fields->elapsed-=GetUIFrameTime();
  if(fields->elapsed<0.0f){
   int limit=10;
   while(fields->elapsed<0.0f){
    fields->elapsed+=fields->period;Slot84();
    fields->period=1.0f/(2.0f+1.0f/fields->period);
    if(--limit<0)break;
   }
   fields->elapsed=fields->period;
  }
 }else{fields->elapsed=(0.0f);fields->period=(0.3f);}
}
ArrowBtn::ArrowBtn(int x,int y,void* watched,int option,int mode,void* handle,float low,float high) : UIArrowButton(x,y,handle) {
 WatchedAnimationPrefix* fields=(WatchedAnimationPrefix*)this;fields->watched=watched;fields->low=low;fields->high=high;fields->option=option;fields->mode=mode;}

void ArrowBtn::Slot84(void) {
 WatchedAnimationPrefix* fields=(WatchedAnimationPrefix*)this;
 float step=(fields->high-fields->low)/(float)(fields->option-1);
 *(float*)fields->watched+=(float)fields->mode*step;
 *(float*)fields->watched=step*(float)(int)((0.5f)+*(float*)fields->watched/step);
 if(*(float*)fields->watched<fields->low)*(float*)fields->watched=fields->low;
 if(*(float*)fields->watched>fields->high)*(float*)fields->watched=fields->high;
}
IntArrowBtn::IntArrowBtn(int x,int y,int* watched,int low,int high,int step,void* handle) : UIArrowButton(x,y,handle) {
 IntegerAnimationPrefix* fields=(IntegerAnimationPrefix*)this;fields->watched=watched;fields->low=low;fields->high=high;fields->step=step;}
void IntArrowBtn::Slot84(void) {
 IntegerAnimationPrefix* fields=(IntegerAnimationPrefix*)this;bool wrap=fields->high-fields->low==2;
 *fields->watched+=fields->step;
 if(*fields->watched>=fields->high){if(wrap)*fields->watched=fields->low;else *fields->watched=fields->high-1;}
 if(*fields->watched<fields->low){if(wrap)*fields->watched=fields->high-1;else *fields->watched=fields->low;}
}
ScrollBtn::ScrollBtn(int x,int y,ObservedScrollState* state,int direction,void* handle) : UIArrowButton(x,y,handle) {
 ScrollAnimationPrefix* fields=(ScrollAnimationPrefix*)this;fields->direction=direction;fields->state=state;}
void ScrollBtn::Slot84(void) {
 ScrollAnimationPrefix* fields=(ScrollAnimationPrefix*)this;
 if(fields->direction==1){
  ObservedScrollState* state=fields->state;state->offset++;
  int maximum=state->size-state->visible;if(state->offset>maximum)state->offset=maximum;
  if(state->offset<0)state->offset=0;
 }else{
  ObservedScrollState* state=fields->state;state->offset--;
  int maximum=state->size-state->visible;if(state->offset>maximum)state->offset=maximum;
  if(state->offset<0)state->offset=0;
 }
}
StaticText::StaticText(int x,int y,const char* label,int height,int* value,int width) : UILabel(x,y,width,height,0,0) {((WidgetFragment*)this)->label=label;
 strcpy((char*)this+0x268,label);((WidgetFragment*)this)->value=value;UpdateWidgetBounds(this);}
void StaticText::Slot7C(void) {UIWidget::Slot7C();CaptionBufferPrefix* f=(CaptionBufferPrefix*)this;const char* label=f->label;if(strcmp(label,f->text)!=0){strcpy(f->text,label);UpdateWidgetBounds(this);WidgetMarkDirty(this);}}
int StaticText::Slot84(void) {int* value=((WidgetFragment*)this)->value;if(value)return *value;return 0;}
void ColorRect::Slot24(void* context) {SetCurrentCanvas(reinterpret_cast<gxCanvas*>(context));FillCanvasRect(((WidgetFragment*)this)->x,((WidgetFragment*)this)->y,((WidgetFragment*)this)->width,((WidgetFragment*)this)->height,(int)((WidgetFragment*)this)->label);}

// Nothing calls this one, so the linker stripped it; StaticText's inline destructor comes out here. Parameters are a guess.
CustomText::CustomText(int x, int y, const char* label, int* value, int width) : StaticText(x, y, label, 8, value, width) {}

CustomText::CustomText(RotatingChoiceDescriptorNew* desc,const char* label,int* value) : StaticText(desc->x,desc->y,label,8,value,desc->width) {RotatingChoiceFieldsNew* f=(RotatingChoiceFieldsNew*)this;f->mode=(u32)desc->flags>>31;
UIStyleInputFields spec={};spec.fontName=desc->name;spec.height=desc->scale;spec.field08=desc->flags;spec.words0C[0]=desc->option90;spec.words0C[1]=desc->option90;spec.words0C[4]=desc->option84;spec.words0C[7]=desc->option94;spec.words0C[8]=desc->option94;spec.field38=desc->option84;
int resource=AllocUIStyle(&spec);f->resource=resource;((WidgetFragment*)this)->height=resource;UpdateWidgetBounds(this);
ChoicePoseNew pose;pose.basis.m[0][0]=(1.0f);pose.basis.m[0][1]=(0.0f);pose.basis.m[0][2]=(0.0f);pose.basis.m[1][0]=(0.0f);pose.basis.m[1][1]=(1.0f);pose.basis.m[1][2]=(0.0f);pose.basis.m[2][0]=(0.0f);pose.basis.m[2][1]=(0.0f);pose.basis.m[2][2]=(1.0f);pose.translation.v[0]=(0.0f);pose.translation.v[1]=(0.0f);pose.translation.v[2]=(0.0f);
Vec input={(float)desc->x-(320.0f),(240.0f)-(float)desc->y,0.0f};ChoiceApplyOffsetNew(&pose,&input);
float x,y,z;memcpy(&x,&desc->rx,4);memcpy(&y,&desc->ry,4);memcpy(&z,&desc->rz,4);
if((0.0f)==x&&(0.0f)==y&&(0.0f)==z)f->pose=0;else{Vec rotation={(0.017453292f)*x,(0.017453292f)*y,(0.017453292f)*z};RotationMatrix matrix;Mat3FromEuler(&matrix,*(const RotationVec*)&rotation);Mat3Mul(&pose.basis,&matrix,&pose.basis);input.x=-input.x;input.y=-input.y;ChoiceApplyOffsetNew(&pose,&input);f->pose=CreateUIContext(&pose,(1.0f));}}
CustomText::~CustomText(void) {RotatingChoiceFieldsNew* f=(RotatingChoiceFieldsNew*)this;if(f->pose){DeleteUIContext(f->pose);f->pose=0;}ReleaseUIStyleRecord(f->resource);}
void CustomText::Slot28(void) {FullDrawStatePrefix scope;/* The context stack retains this record through drawing and pop. */RotatingChoiceFieldsNew* f=(RotatingChoiceFieldsNew*)this;if(f->pose){const UIContext* context=GetTopUIContext();CombineUIContexts(&scope,f->pose,context);AppendNodeToUIList(&scope);}UILabel::Slot28();if(f->pose)PopUIContext();}
Column::Column(FormattedChoiceDescriptor* desc, UITable* provider, int column) : UIWidget((WidgetDesc*)desc) {InitColumnWidget(this,desc->width,desc->height,provider,column,desc->name,desc->font,desc->option90,desc->optiona4,desc->option94,desc->option98,(int)desc->lineHeight,desc->option84);}
void InitColumnWidget(UIWidget* self,int width,int height,UITable* list,int column,const char* font,int flags,int value,int unused,int first,int second,int rowHeight,int third){PageTextPrefix* f=(PageTextPrefix*)self;int horizontal=0;f->column=column;f->list=list;f->rowHeight=rowHeight;f->image=0;int vertical=0;if(flags&4)horizontal=width/2;else if(flags&2)horizontal=width;if(flags&0x60)vertical=rowHeight;else if(flags&0x10)vertical=rowHeight/2;UIStyleInputFields spec={};spec.fontName=font;spec.field08=flags;spec.words0C[0]=value;spec.words0C[1]=second;spec.words0C[2]=third;spec.words0C[3]=horizontal;spec.words0C[4]=vertical;spec.words0C[7]=first;spec.words0C[8]=second;spec.words0C[9]=third;spec.words0C[10]=horizontal;spec.field38=vertical;f->font=AllocUIStyle(&spec);f->iconOffset=(CalculateStyleTextHeight(f->font,"Foo")-23)/2;AddWidgetNotify(self,0,&list->changes,4);list->SetVisible(height/rowHeight);}
Column::~Column(void) {PageTextPrefix* f=(PageTextPrefix*)this;ReleaseUIStyleRecord(f->font);if(f->image)ReleaseImage(f->image);}
void Column::Slot28(void) {PageTextPrefix* f=(PageTextPrefix*)this;int end;int x=left;int start=f->list->page*f->list->visible;int y=top;end=start+f->list->visible;if(f->list->used<end)end=f->list->used;int zero=0;for(int i=start;i<end;i++){int flags=0;const char* label=f->list->Get(i,f->column,&flags);if(flags>2){flags-=3;float px,py;CalculateScreenPosition(&px,&py,x-28,y+f->iconOffset);if(f->image){int frame=flags%GetImagePictureCount(f->image);DrawImageWithParams(f->image,frame,px,py,(0.0f),(25.0f),(25.0f));}}DrawStyledText(f->font,x,y,0,0,0,label,flags,zero,(1.0f));y+=f->rowHeight;}}
void RichCaption::Slot24(void* context) {SetCurrentCanvas(reinterpret_cast<gxCanvas*>(context));RichCaptionPrefix* f=(RichCaptionPrefix*)this;DrawTextWithFormatting(f->renderer,0,9,left,top,f->label);}
Numeric::Numeric(int x,int y,float* value,float scale,const char* format,float bias,int height) : UILabel(x,y,0,height,0,0), value(value) {FloatFormatPrefix* f=(FloatFormatPrefix*)this;f->scale=scale;f->bias=bias;f->format=format;f->text[0]=0;AddWidgetNotify(this,0,value,4);UpdateFloatWidgetText(this);}
void UpdateFloatWidgetText(UILabel* self){FloatFormatPrefix* f=(FloatFormatPrefix*)self;sprintf(f->text,f->format,*f->value*f->scale+f->bias);ReplacePeriodsWithSeparator(f->text);UpdateWidgetBounds(self);WidgetMarkDirty(self);}
void Numeric::Slot74(int, void*) {UpdateFloatWidgetText(this);}
SpinCtl::SpinCtl(int x,int y,FullFormatDispatch* target,int height,int left,int right,int lineY) : UILabel(x,y,0,height,0,0), target(target) {ExtendedFormatPrefix* f=(ExtendedFormatPrefix*)this;f->left=left;f->right=right;f->lineY=lineY;void* buffer;int size;target->Bind(&buffer,&size);if(size>0)AddWidgetNotify(this,0,buffer,size);RefreshSpinCtlText(this);f->focus=0;f->token=MakeWidgetToken(x,y);}
void SpinCtl::Slot14(void) {if(fn_80129BC4(this)){focus=UpdateMenuEntries(window,token,this);AddWidgetNotify(this,1,focus,4);}}
void SpinCtl::Slot28(void) {UILabel::Slot28();if(this->left!=this->right){int selected=0;if(focus&&token==*focus)selected=1;void* left=fn_8021165C(0,2);void* right=fn_8021165C(1,2);float zero=(0.0f);float x=zero,y=zero;CalculateScreenPosition(&x,&y,this->left,lineY);if(target->CanPrevious())DrawImageFrame(left,selected,x,y,zero);CalculateScreenPosition(&x,&y,this->right,lineY);if(target->CanNext())DrawImageFrame(right,selected,x,y,zero);}}
void SpinCtl::Slot74(int, void*) {RefreshSpinCtlText(this);}
void RefreshSpinCtlText(UILabel* self){FormatPrefix* f=(FormatPrefix*)self;f->target->Format(f->text,80);UpdateWidgetBounds(self);WidgetMarkDirty(self);}
int SpinCtl::Slot64(int key) {if(!focus)return 0;if(token!=*focus)return 0;float old=target->Value();switch(key){case 0x127:target->Increase();if(ObservedAbsDecision(old-target->Value())<=__float_epsilon[0])SuppressKeySound();return 1;case 0x125:target->Decrease();if(ObservedAbsDecision(old-target->Value())<=__float_epsilon[0])SuppressKeySound();return 1;case 0x126:if(((ChoiceWindowPrefix*)window)->depth>1){UpdateWindowMenuSelection(window);return 1;}break;case 0x128:if(((ChoiceWindowPrefix*)window)->depth>1){UpdateMenuSelection(window);return 1;}break;}return 0;}
int SpinCtl::Slot84(void) {Bound2a8* f=(Bound2a8*)this;return !f->focus?0:*f->focus==f->token;}
SpinText::SpinText(int x,int y,FullFormatDispatch* target,int height,int left,int right,int lineY,const char* label,int alignment) : UILabel(x,y,0,height,0,0), target(target) {ExtendedLabeledFormatPrefix* f=(ExtendedLabeledFormatPrefix*)this;f->left=left;f->right=right;f->lineY=lineY;f->label=label;if(alignment==1)f->side=0;else f->side=1;f->labelLeft=left;f->font=8;int labelEnd=right+GetImageWidth(fn_8021165C(1,2));f->labelRight=labelEnd-CalculateStyleTextWidth(f->font,label);f->showArrows=0;void* buffer;int size;target->Bind(&buffer,&size);if(size>0)AddWidgetNotify(this,0,buffer,size);UpdateFormatWidgetText(this);f->focus=0;f->token=MakeWidgetToken(x,y);}
void SpinText::Slot14(void) {if(fn_80129BC4(this)){focus=UpdateMenuEntries(window,token,this);AddWidgetNotify(this,1,focus,4);}}
void SpinText::Slot28(void) {UILabel::Slot28();int selected=0;if(focus&&*focus==token)selected=1;unsigned int flags=selected!=0;if(side==0&&label)DrawStyledText(font,labelLeft,lineY-3,0,0,0,label,flags,1,(0.0f));else if(side==1&&label)DrawStyledText(font,labelRight,lineY-3,0,0,0,label,flags,1,(0.0f));if(this->left!=this->right&&showArrows){selected=0;if(focus&&token==*focus)selected=1;void* left=fn_8021165C(0,2);void* right=fn_8021165C(1,2);float x=(0.0f),y=(0.0f);CalculateScreenPosition(&x,&y,this->left,lineY);if(target->CanPrevious())DrawImageFrame(left,selected,x,y,(0.0f));CalculateScreenPosition(&x,&y,this->right,lineY);if(target->CanNext())DrawImageFrame(right,selected,x,y,(0.0f));}}
void SpinText::Slot74(int, void*) {UpdateFormatWidgetText(this);}
void UpdateFormatWidgetText(UILabel* self){FormatPrefix* f=(FormatPrefix*)self;f->target->Format(f->text,80);UpdateWidgetBounds(self);WidgetMarkDirty(self);}
int SpinText::Slot64(int key) {if(!focus)return 0;if(token!=*focus)return 0;float old=target->Value();switch(key){case 0x127:if(showArrows){target->Increase();if(ObservedAbsDecision(old-target->Value())<=__float_epsilon[0])SuppressKeySound();return 1;}else if(((ChoiceWindowPrefix*)window)->depth>1){MoveMenuHorizontalBack(window);return 1;}break;case 0x125:if(showArrows){target->Decrease();if(ObservedAbsDecision(old-target->Value())<=__float_epsilon[0])SuppressKeySound();return 1;}else if(((ChoiceWindowPrefix*)window)->depth>1){MoveMenuHorizontal(window);return 1;}break;case 0x126:if(!showArrows&&((ChoiceWindowPrefix*)window)->depth>1){MoveMenuVertical(window);return 1;}break;case 0x128:if(!showArrows&&((ChoiceWindowPrefix*)window)->depth>1){MoveMenuVerticalBack(window);return 1;}break;case 13:showArrows=!showArrows;return 1;case 27:if(showArrows){showArrows=0;return 1;}return 0;}return 0;}
int SpinText::Slot84(void) {return 0;}
SpinArrow::SpinArrow(int x,int y,void* handle,int direction,FormatTarget* target) : UIArrowButton(x,y,handle), direction(direction) {DirectionPrefix* f=(DirectionPrefix*)this;f->target=target;}
void SpinArrow::Slot84(void) {if(direction>0)target->Increase();else target->Decrease();}
SpinSldr::SpinSldr(int x, int y, int dx, int dy, ObservedValueProvider* provider) : UIWidget(x,y,x+dx,y+dy,0) {
 ProviderWidgetPrefix* fields=(ProviderWidgetPrefix*)this;fields->provider=provider;fields->active=0;
 void* value;int bytes;provider->Read(&value,&bytes);if(bytes>0)AddWidgetNotify(this,0,value,bytes);
 fields->first=gxGetImage("HGSlider.img");fields->second=gxGetImage("HGTab.img");
 fields->width=GetImageWidth(fields->second);fields->elapsed=(-1.0f);}
SpinSldr::~SpinSldr(void) {ProviderWidgetPrefix* fields=(ProviderWidgetPrefix*)this;
  ReleaseImage(fields->first);ReleaseImage(fields->second);}
// Reconstructed unused int-to-float conversion work observed in the original.
// MWCC retains integer conversion setup/stores; the original spelling and purpose are unknown.
void SpinSldr::Slot24(void* context) {
 SetCurrentCanvas(reinterpret_cast<gxCanvas*>(context));GaugeValuePrefix* f=(GaugeValuePrefix*)this;f->target->Value();float span=(float)(Slot78()-f->inset);}
void SpinSldr::Slot28(void) {
 GaugeValuePrefix* f=(GaugeValuePrefix*)this;float x=(float)(left-gLayoutWidth/2);float y=(float)(gLayoutHeight/2-top);DrawImageFrame(f->background,0,x,y-(8.0f),(0.0f));float value=f->target->Value();int width=Slot78();int pixel=(int)(value*(float)(width-f->inset));pixel+=left;CalculateScreenPosition(&x,&y,pixel,top+3);DrawImageFrame(f->marker,0,x,y,(0.0f));}
void SpinSldr::Slot3C(int x, int y) {
 ProviderWidgetPrefix* fields=(ProviderWidgetPrefix*)this;
 if(!fields->active){fields->active=1;fields->elapsed=fields->provider->Value();}
 int left=this->left;
 if(x<left-32||y<top-32||x>left+Slot78()+32||y>bottom+32){fields->provider->SetValue(fields->elapsed);}
 else{
  int left=this->left,knob=fields->width;int width=Slot78();
  float denominator=(float)(width-knob);float ratio=(float)(x-left-knob/2)/denominator;
  fields->provider->SetValue(MaxF(MinF(1.0f,ratio),0.0f));
 }
}
void SpinSldr::Slot4C(int x, int y) {
 if(((ProviderWidgetPrefix*)this)->active)((PointerEventDispatch*)this)->Slot3c(x,y);}
void SpinSldr::Slot40(int x, int y) {
 ((RowInputDispatch*)this)->Slot4c(x,y);((ProviderWidgetPrefix*)this)->active=0;}
IntNumeric::IntNumeric(int x,int y,int* value,float scale,const char* format,float bias,int height) : UILabel(x,y,0,height,0,0) {
 NumericCaptionPrefix* fields=(NumericCaptionPrefix*)this;fields->value=value;fields->scale=scale;fields->bias=bias;fields->format=format;
 *((char*)this+0x264)=0;AddWidgetNotify(this,0,value,4);UpdateNumericDisplay(this);}
void UpdateNumericDisplay(UILabel* self){
 NumericCaptionPrefix* fields=(NumericCaptionPrefix*)self;
 float number=fields->bias+(float)*fields->value*fields->scale;
 sprintf(fields->text,fields->format,(int)((0.5f)+number));
 ReplacePeriodsWithSeparator(fields->text);UpdateWidgetBounds(self);WidgetMarkDirty(self);
}
void IntNumeric::Slot74(int, void*) {UpdateNumericDisplay(this);}
Multi::Multi(int x,int y,int* value,const char* list,int height,int first,int second,int style) : UILabel(x,y,0,height,0,0) {
 ChoiceWidgetPrefix* fields=(ChoiceWidgetPrefix*)this;
 fields->first=first;fields->second=second;fields->style=style;fields->value=value;fields->count=0;
 fields->choices=(const char**)operator new[](CountNullTerminatedStrings(list)*4,"multi_vlist");
 while(*list){fields->choices[fields->count++]=list;list+=strlen(list)+1;}
 AddWidgetNotify(this,0,value,4);UpdateChoiceWidgetText(this);fields->focus=0;fields->token=MakeWidgetToken(x,y);}
void Multi::Slot14(void) {
 if(fn_80129BC4(this)){

  focus=UpdateMenuEntries(window,token,this);
  AddWidgetNotify(this,1,focus,4);
 }
}
int Multi::Slot84(void) {

 if(!focus)return 0;
 if(enabled)return *focus==token;
 return 4;
}
int Multi::Slot64(int key) {

 if(!focus)return 0;
 if(token!=*focus)return 0;
 switch(key){
 case 0x127:
  if(*value<count-1)++*value;else *value=0;
  return 1;
 case 0x125:
  if(*value>0)--*value;else *value=count-1;
  return 1;
 case 0x126:
  if(((ChoiceWindowPrefix*)window)->depth>1){UpdateWindowMenuSelection(window);return 1;}
  break;
 case 0x128:
  if(((ChoiceWindowPrefix*)window)->depth>1){UpdateMenuSelection(window);return 1;}
  break;
 }return 0;
}
Multi::~Multi(void) {operator delete[](((ChoiceWidgetPrefix*)this)->choices);}
void Multi::Slot28(void) {
    float x;
    float y;
    int *focus;
    int selected;
    void *firstImage;
    void *secondImage;
    float zero;
    float firstWidth;
    float secondWidth;
    float scale;
    float firstHeight;
    float secondHeight;

    UILabel::Slot28();
    if ((int) first != (int) second) {
        focus = this->focus;
        selected = 0;
        if ((focus != 0) && ((int) token == (int) *focus)) {
            selected = 1;
        }
        firstImage = fn_8021165C(0, 2);
        secondImage = fn_8021165C(1, 2);
        scale = GetTopUIContext()->unk34;
        zero = (0.0f);
        x = zero;
        y = zero;
        CalculateScreenPosition(&x, &y, (int) first, (int) style);
        firstHeight = scale * (float) GetImageHeight(firstImage);
        firstWidth = (float) GetImageWidth(firstImage);
        DrawImageWithParams(firstImage, selected, x, y - ((float) GetImageHeight(firstImage) - firstHeight), zero, firstWidth, firstHeight);
        CalculateScreenPosition(&x, &y, (int) second, (int) style);
        secondHeight = scale * (float) GetImageHeight(secondImage);
        secondWidth = (float) GetImageWidth(secondImage);
        DrawImageWithParams(secondImage, selected, x, y - ((float) GetImageHeight(secondImage) - secondHeight), zero, secondWidth, secondHeight);
    }
}
void Multi::Slot24(void* context) {
 SetCurrentCanvas(reinterpret_cast<gxCanvas*>(context));
 if(focus&&token==*focus){
  int x=left,y=top;int width=Slot78();
  FillCanvasRect(x,y,x+width,bottom,gColorBlack);
 }
 UILabel::Slot24(context);
}
void Multi::Slot3C(int, int) {}
void Multi::Slot74(int, void*) {UpdateChoiceWidgetText(this);}
void UpdateChoiceWidgetText(UILabel* self){
 ChoiceWidgetPrefix* fields=(ChoiceWidgetPrefix*)self;int value=*fields->value;
 if(value>=0&&value<fields->count)strcpy((char*)self+0x268,fields->choices[value]);
 else strcpy((char*)self+0x268,"???");
 UpdateWidgetBounds(self);WidgetMarkDirty(self);
}
CustomMulti::CustomMulti(int x,int y,int* value,const char* list,const char* first,int second,int third,int fourth) : Multi(x,y,value,list,8,0,0,0) {
 UIStyleInputFields spec={};spec.fontName=first;spec.field08=second;spec.words0C[0]=third;spec.words0C[1]=third;spec.words0C[2]=fourth;
 spec.words0C[7]=third;spec.words0C[8]=third;spec.words0C[9]=fourth;
 int resource=AllocUIStyle(&spec);((ChoiceResourcePrefix*)this)->resource=resource;textStyle=resource;
 UpdateWidgetBounds(this);}
CustomMulti::~CustomMulti(void) {ReleaseUIStyleRecord(((ChoiceResourcePrefix*)this)->resource);}
MutableMulti::MutableMulti(int x,int y,int dx,int dy,int height,ChoiceProviderDispatch* provider) : UILabel(x,y,0,height,dx,dy) {
 ProviderChoicePrefix* fields=(ProviderChoicePrefix*)this;float time=GetElapsedSeconds()-(0.3f);
 fields->provider=provider;fields->fontResource=height;fields->nextTime=time;fields->previousTime=time;fields->focus=0;
 fields->token=MakeWidgetToken(x,y);}
const char* MutableMulti::Slot88(void) {return ((ProviderChoicePrefix*)this)->provider->Text();}
void MutableMulti::Slot14(void) {
 if(fn_80129BC4(this)){
  focus=UpdateMenuEntries(window,token,this);AddWidgetNotify(this,1,focus,4);
 }
}
int MutableMulti::Slot84(void) {

 if(!focus)return 0;
 if(enabled){int status;if(provider->Modal())status=provider->Selected();else status=(*focus==token);return status!=0;}
 return 4;
}
int MutableMulti::Slot64(int key) {

 if(provider->Modal()){if(!provider->AcceptsKeys())return 0;}
 else{if(!focus)return 0;if(token!=*focus)return 0;}
 switch(key){
 case 0x127:
  if(provider->HasNext()){provider->Next();nextTime=GetElapsedSeconds();}else SuppressKeySound();return 1;
 case 0x125:
  if(provider->HasPrevious()){provider->Previous();previousTime=GetElapsedSeconds();}else SuppressKeySound();return 1;
 case 0x126:
  if(!provider->Modal()&&((ChoiceWindowPrefix*)window)->depth>1){UpdateWindowMenuSelection(window);UpdateUIPulse(0);return 1;}break;
 case 0x128:
  if(!provider->Modal()&&((ChoiceWindowPrefix*)window)->depth>1){UpdateMenuSelection(window);UpdateUIPulse(0);return 1;}break;
 }return 0;
}
void MutableMulti::Slot28(void) {
 ProviderChoicePrefix* fields=(ProviderChoicePrefix*)this;int selected;
 if(fields->provider->Modal())selected=fields->provider->Selected();
 else{selected=0;if(fields->focus&&fields->token==*fields->focus)selected=1;}
 float x=(0.0f),y=(0.0f);CalculateScreenPosition(&x,&y,left,top);
 float available=(float)Slot78()+gCurrentUnits->margin;
// Reconstructed unused int-to-float conversion work observed in the original.
// MWCC retains integer conversion setup/stores; the original spelling and purpose are unknown.
 float unusedHeight=(float)(this->bottom-this->top);
 UILabel::Slot28();
 int previousFrame;if(selected){float now=GetElapsedSeconds();if((0.3f)+fields->previousTime>=now)previousFrame=2;else previousFrame=1;}else previousFrame=0;
 int nextFrame;if(selected){float now=GetElapsedSeconds();if((0.3f)+fields->nextTime>=now)nextFrame=2;else nextFrame=1;}else nextFrame=0;
 gArtSet* previousArrow=static_cast<gArtSet*>(GetBlinkerArt(0));gArtSet* nextArrow=static_cast<gArtSet*>(GetBlinkerArt(1));
 float previousOffset=ObservedArrowOffset(&fields->previousTime),nextOffset=ObservedArrowOffset(&fields->nextTime);
 float baseX=x+(float)GetStyleMargin(fields->fontResource,0,3);
 GetStyledTextWidth(fields->fontResource,fields->provider->Text());
 y-=(float)GetStyleMargin(fields->fontResource,1,3);
 float previousX=baseX-GetPictureWidth(previousArrow,previousFrame)-previousOffset;float nextX=baseX;
 nextX+=nextOffset;
 u32 align=fn_8022AA84(fields->fontResource);
 if(align&4){float half=available/2.0f;previousX-=half;nextX+=half;}
 else{if(align&2)previousX-=available;if(!(align&2))nextX+=available;}
 u32 previousColor=0xffffffffu,nextColor=0xffffffffu;
 if(!fields->provider||!fields->provider->HasPrevious())previousColor=ObservedArrowColor(&fields->previousTime);
 if(!fields->provider||!fields->provider->HasNext())nextColor=ObservedArrowColor(&fields->nextTime);
 if((!fields->provider||fields->provider->HasPrevious())||ObservedAbsDecision(previousOffset)>__float_epsilon[0]){
  if(previousArrow){float width=GetPictureWidth(previousArrow,previousFrame);float height=GetArtHeight(previousArrow,previousFrame);
   DrawArtPictureRect(previousArrow, previousX, y+height/2.0f, (0.0f), width, height, previousFrame, previousColor);}
 }
 if((!fields->provider||fields->provider->HasNext())||ObservedAbsDecision(nextOffset)>__float_epsilon[0]){
  if(nextArrow){float width=GetPictureWidth(nextArrow,nextFrame);float height=GetArtHeight(nextArrow,nextFrame);
   DrawArtPictureRect(nextArrow, nextX, y+height/2.0f, (0.0f), width, height, nextFrame, nextColor);}
 }
}
ListBox::ListBox(int x,int y,int width,int height,StringList* list,int* selected,ObservedListViewport* view) : UIWidget(x,y,x+width,y+height,0) {
  RowListPrefix *fields = (RowListPrefix *) (this);
  fields->active = 0;
  fields->direction = 0;
  fields->elapsed = (0.0f);
  int rowHeight = CalculateStyleTextHeight(7, "A") + 2;
  fields->columns = width / 8;
  fields->list = list;
  fields->rowHeight = rowHeight;
  fields->selected = selected;
  fields->view = view;
  fields->rows = height / rowHeight;
  if (view)
  {
    view->total = list->used;
    view->page = fields->rows;
    AddWidgetNotify(this, 0, view, 12);
    UpdateListSelection(this);
  }
  AddWidgetNotify(this, 0, selected, 4);
  AddWidgetNotify(this, 0, &list->added, 4);
  }
void ListBox::Slot4C(int unusedX, int y) {RowInputReceiverNew* fields=(RowInputReceiverNew*)this;
    RowInputViewNew *initialView;
    int page;
    int scratch;
    int row;
    int start;

    fields->direction = 0;
    if ((int) fields->active != 0) {
        if ((int) fields->shown != 0) {
            fields->dirty = 1;
        }
        initialView = fields->view;
        start = 0;
        if (initialView != 0) {
            start = initialView->start;
        }
        scratch = fields->top;
        scratch = y - scratch;
        scratch -= 2;
        row = start + (scratch / (int) fields->rowHeight);
        if (row < 0) {
            row = 0;
        }
        scratch = fields->list->count;
        if (row >= scratch) {
            row = scratch - 1;
        }
        if (initialView != 0) {
            scratch = initialView->start;
            if (row < scratch) {
                fields->direction = -1;
                row = scratch;
            }
            // Preserve the original 32-bit address/integer register lifetime.
            // The typed pointer alternative is retained in the research review for a movable PC build.
            scratch = (int) fields->view;
            page = ((RowInputViewNew*)scratch)->page;
            scratch = ((RowInputViewNew*)scratch)->start;
            scratch += page;
            if (row >= scratch) {
                fields->direction = 1;
                row = scratch - 1;
            }
        }
        if (row >= 0) {
            RowInputListNew* currentList=fields->list;
            if (row < currentList->count) {
                *fields->selected = row;
            }
        }
    }
}
void ListBox::Slot7C(void) {
 UIWidget::Slot7C();
 if(view&&direction){
  this->elapsed+=GetUIFrameTime();float elapsed=this->elapsed;
  if(elapsed<(0.0f)||elapsed>=(0.15f)){
   float remaining=this->elapsed-(0.15f);float cap=(-0.15f);
   this->elapsed=cap>remaining?cap:remaining;
   SetListViewport(view,view->start+direction);
   if(direction<0)*selected=view->start;
   else *selected=view->start+view->page-1;
  }
 }else this->elapsed=(0.0f);
}
void ListBox::Slot24(void* context) {
 int drawY;int drawX;int color,index;int start=0;if(view)start=view->start;
 UIWidget::Slot24(context);SetCurrentCanvas(reinterpret_cast<gxCanvas*>(context));int flags=0;color=gColorGray;
 for(int row=0;row<rows&&(index=row+start,list->Get(index,&flags)!=0);++row){
  int x,y;bool selected=*this->selected==index;
  if(selected){x=left;y=this->top;int width=x+Slot78();
   {int h=rowHeight;int bottom=(row+1)*h;int top=row*h;FillCanvasRect(x+2,y+top+2,width-2,y+bottom+2,color);}
  }
  int disabled=flags!=0?2:0;selected=selected!=0;drawY=this->top;drawX=left;const char* label=list->Get(index,0);DrawStyledTextWithEffects(7,drawX+2,drawY+row*rowHeight+2,label,selected|disabled);
 }
}
void ListBox::Slot28(void) {
 int y;int x;int start=0;if(view)start=view->start;int flags=0;int index;
 for(int row=0;row<rows&&(index=row+start,list->Get(index,&flags)!=0);++row){
 int disabled;bool selected;y=top;x=left;selected=*this->selected==index;disabled=flags!=0?2:0;selected=selected!=0;
 const char* label=list->Get(index,0);
 DrawStyledText(7,x+2,y+row*rowHeight+2,0,0,0,label,selected|disabled,0,(1.0f));
 }
}
int ListBox::Slot64(int key) {

 switch(key){
 case 0x126:if(*this->selected>0)--*this->selected;UpdateListSelection(this);return 1;
 case 0x128:if(*this->selected+1<this->list->used)++*this->selected;UpdateListSelection(this);return 1;
 case 0x122:{int last=this->list->used-1;int next=*this->selected+view->page;*this->selected=last<next?last:next;
 SetListViewport(view,view->start+view->page);
 UpdateListSelection(this);return 1;}
 case 0x121:{int next=*this->selected-view->page;*this->selected=next<0?0:next;
 SetListViewport(view,view->start-view->page);
 UpdateListSelection(this);return 1;}
 case 0x124:*this->selected=0;UpdateListSelection(this);return 1;
 case 0x123:*this->selected=this->list->used-1;UpdateListSelection(this);return 1;
 }return 0;
}
void UpdateListSelection(UIWidget* self){
 RowListPrefix* fields=(RowListPrefix*)self;if(!fields->view)return;
 if(*fields->selected>fields->view->start+fields->view->page-1){
  SetListViewport(fields->view,*fields->selected-fields->view->page+1);
 }
 if(*fields->selected<fields->view->start){SetListViewportValue(*fields->selected,fields->view);}
}

// Nothing calls this, so the linker stripped it; ListBox's inline destructor comes out here. Parameters are a guess.
DropdownList::DropdownList(int x, int y, int w, int h, StringList* list, int* selected) : ListBox(x, y, w, h, list, selected, 0) {
    width = w;
    height = h;
}

void DropdownList::Slot24(void* context) {DropdownRowPrefix* f=(DropdownRowPrefix*)this;if(f->list.active){Slot1C(left,bottom+3);int height=bottom-top;int width=Slot78();SetWidgetSize(this,f->width,f->height);ListBox::Slot24(context);SetWidgetSize(this,width,height);Slot1C(left,top*2-3-bottom);}SetCurrentCanvas(reinterpret_cast<gxCanvas*>(context));UIWidget::Slot24(context);int y,x;x=left;y=top;int width=Slot78();FillCanvasRect(x,y,x+width,bottom,gColorGray);const char* label=f->list.list->Get(*f->list.selected,0);char buffer[80];sprintf(buffer,"%-*s `",f->list.columns,label?label:"");DrawCanvasText(left+1,top+1,buffer,gColorBlack);}
Input::Input(int x,int y,int width,int height,char* buffer,int capacity,int stride,int font,bool clear) : UIWidget(x,y,x+width,y+height+3,0) {
 if(clear)buffer[0]=0;TextEntryPrefix* fields=(TextEntryPrefix*)this;
 fields->buffer=buffer;fields->font=font;fields->capacity=capacity<0?-capacity:capacity;fields->stride=stride;
 if(stride==1&&capacity>0)fields->second=gxGetImage("slider.img");else fields->second=0;
 fields->state=0;fields->first=gxGetImage("ibeam.img");fields->cursor=strlen(buffer);
 AddWidgetNotify(this,0,buffer,fields->capacity*fields->stride);
 if(fields->second){int height=GetImageHeight(fields->second);int width=Slot78();SetWidgetSize(this,width,height);}
 }
// NOTE (legitimate source: invented name and body, linker-stripped in retail): retail keeps this message in .data right after "ibeam.img" but no code reads it;
// a never-called global function keeps its literal in creation order (the linker strips its code; helper name and body unproven).
void WidgetGetLineBadRow(int row) { GamePanic("GetLine: bad row %d", row); }

Input::~Input(void) {TextEntryPrefix* fields=(TextEntryPrefix*)this;
  ReleaseImage(fields->first);if(fields->second)ReleaseImage(fields->second);}
void Input::Slot24(void* context) {
    int cursorX;
    int cursorY;
    int caretY;
    int caretX;
    int initialTop;
    int imageTop;
    int finalTop;
    int initialLeft;
    int imageLeft;
    int finalLeft;

    SetCurrentCanvas(reinterpret_cast<gxCanvas*>(context));
    initialLeft = left;
    initialTop = top;
    SetCanvasClip(context, initialLeft, initialTop, initialLeft + Slot78(), bottom);
    UIWidget::Slot24(context);
    if ((void *) second != 0) {
        imageTop = top;
        imageLeft = left;
        fn_80228DC4((ObservedClipPrefix*)context, second, imageLeft, imageTop, Slot78(), 0);
    }
    finalLeft = left;
    finalTop = top;
    SetCanvasClip(context, finalLeft, finalTop, finalLeft + Slot78(), bottom);
    DrawStyledTextWithEffects(font, left, top, buffer, flag19 != 0);
    if ((int) flag19 != 0) {
        CalculateTextCursorPosition(font, buffer, cursor, &cursorX, &cursorY);
        caretY = cursorY + top;
        caretX = cursorX + left;
        DrawCanvasLine(caretX, caretY + 2, caretX, caretY + 0xC, lbl_8055FBF8);
    }
    ResetCanvasClip(context);
}
void Input::Slot28(void) {
float height;
 if(second){
  float x=(float)(left-gLayoutWidth/2);float y=(float)(gLayoutHeight/2-top);
  height=(float)GetImageHeight(second);float width=(float)Slot78();
  DrawImageWithParams(second,0,x,y,(0.0f),width,height);
 }
 DrawStyledText(font,left,top,0,0,0,this->buffer,flag19!=0,0,(1.0f));
 if(flag19){
  float x=(float)(left-gLayoutWidth/2);float y=(float)(gLayoutHeight/2-top);
  char buffer[256];strcpy(buffer,this->buffer);if(cursor>=0)buffer[cursor]=0;
  x+=(float)CalculateStyleTextWidth(font,buffer);height=(float)CalculateStyleTextHeight(font,buffer);
  DrawColoredQuad(0xffffff00u,x,y-(3.0f),(1.0f)+x,(3.0f)+(y-(float)height),(0.0f));
 }
}
void Input::Slot3C(int x, int y) {
cursor=FindNearestCharacterIndex(font,buffer,x-left,y-top);WidgetMarkDirty(this);
}
void Input::Slot74(int, void*) {WidgetMarkDirty(this);((EditorDispatch*)this)->Slot64(0);}
int Input::Slot64(int key) {
 TextEntryPrefix* f=(TextEntryPrefix*)this;char* text=f->buffer;
 if(f->cursor>(int)strlen(text))f->cursor=strlen(text);
 int capacity=f->capacity*f->stride;
 if(!flag19)return 0;
 WidgetMarkDirty(this);
 if((unsigned int)key>=0x160&&(unsigned int)key<=0x169)key=(unsigned short)(key+0xfed0);
 switch(key){
 case 0x124:f->cursor=0;WidgetMarkDirty(this);break;
 case 0x123:f->cursor=strlen(f->buffer);WidgetMarkDirty(this);break;
 case 0x125:if(f->cursor>0){f->cursor--;WidgetMarkDirty(this);}break;
 case 0x127:if((unsigned int)f->cursor<strlen(f->buffer)){f->cursor++;WidgetMarkDirty(this);}break;
  case 0x12e:{text=f->buffer;if(strlen(text)!=0){int index=f->cursor;if((unsigned int)index<strlen(text)){while(f->buffer[index]){f->buffer[index]=f->buffer[index+1];index++;}}}WidgetMarkDirty(this);break;}
 case 8:if(strlen(f->buffer)!=0&&f->cursor>0){int i=--f->cursor;while(f->buffer[i]){f->buffer[i]=f->buffer[i+1];i++;}}WidgetMarkDirty(this);break;
 case 9:if(!IsKeyDown(0xfd))fn_802194F4(this);else FocusPrevFromWidget(this);break;
 default:if(!(key&0x100)&&(unsigned int)key>31){text=f->buffer;if(strlen(text)<(unsigned int)(capacity-1)){int i=strlen(text)+1;while(i>f->cursor){f->buffer[i]=f->buffer[i-1];i--;}f->buffer[f->cursor++]=(char)key;}WidgetMarkDirty(this);}else return UIWidget::Slot64(key);break;
 }
 return 1;
}
CDetect::CDetect(int x,int y,int parameter,Binding* value,int height) : UILabel(x,y,0,height,0,0), parameter(parameter) {BindingFieldPrefix* f=(BindingFieldPrefix*)this;f->value=value;GetBindingText(f->buffer,24,value);AddWidgetNotify(this,0,value,16);UpdateWidgetBounds(this);}
void CDetect::Slot74(int, void*) {GetBindingText(((BindingFieldPrefix*)this)->buffer,24,((BindingFieldPrefix*)this)->value);WidgetMarkDirty(this);}
int UpdateKeyDetect(int* result){InitializeJoyStatus(1);KeyDetect* file=&gKeyDetect;if(FindValidInputBinding(file->binding)){GetBindingText(file->label,24,file->binding);ClearKeyQueue();*result=-2;return 1;}return 0;}
struct WidgetKeyboardFields {char prefix[0x254];char text[24];const char* value;Binding* binding;};
typedef char CaptionContextSize4[sizeof(CaptionContext)==4?1:-1];typedef char WidgetKeyboardFieldsSize274[sizeof(WidgetKeyboardFields)==0x274?1:-1];
extern "C" {void ResetInputBindState();}
extern "C" {int UpdateKeyDetect(int*);}
void CDetect::Slot40(int, int) {
  WidgetKeyboardFields *f = (WidgetKeyboardFields *) (this);
  ResetInputBindState();

  strcpy(gKeyDetect.label, f->text);
  KeyDetect *file = &gKeyDetect;
  file->binding = f->binding;
  MenuItem items[] = {
    MenuItem("title","Set Control",CaptionContext(128)),
    MenuItem("message",3,f->value,128,0),
    MenuItem("no", 0, 0, -1, 0),
    MenuItem(27, -1),
    lbl_80490920
  };





  MenuDesc desc = {"cancel.lyt",0,UpdateKeyDetect,0,0};
  desc.items = items;
  if ((-2) == UIDoMappedDialog(&desc, -999, -999, 1))
  {
    strcpy(f->text, file->label);
    UpdateWidgetBounds(this);
  }
  ClearWidgetWindowFocus(this);
  WidgetMarkDirty(this);
}
Slider::Slider(int x,int y,int width,int height,float* value,float minimum,int rate,float maximum) : UIWidget(x,y,x+width,y+height,0) {FloatSliderPrefix* f=(FloatSliderPrefix*)this;f->value=value;f->minimum=minimum;f->maximum=maximum;f->dragging=0;f->rate=InlineWidgetAbsolute(rate);f->negative=rate<0;f->background=gxGetImage("slider1.img");f->marker=gxGetImage("slider2.img");f->oldX=left;f->oldY=top;f->oldWidth=Slot78();f->oldHeight=bottom-top;int newHeight=GetImageHeight(f->background);if(bottom-top>newHeight)newHeight=bottom-top;SetWidgetSize(this,Slot78()-1,newHeight);AddWidgetNotify(this,0,value,4);f->focus=0;f->token=MakeWidgetToken(x,y);}
void Slider::Slot14(void) {
    UIWidget* self=this;if(fn_80129BC4(self)){Bound274* f=(Bound274*)self;f->focus=UpdateMenuEntries(self->window,f->token,self);AddWidgetNotify(self,1,f->focus,4);}}
int Slider::Slot64(int key) {
if(!focus)return 0;if(token!=*focus)return 0;float old=*this->value;switch(key){case 0x127:{int index=(int)((0.005f)+(float)(rate-1)*(old-minimum)/(maximum-minimum));float value=minimum+(float)(index+1)*(maximum-minimum)/(float)(rate-1);if(value<minimum)value=minimum;if(value>maximum)value=maximum;*this->value=value;if(ObservedAbsDecision(*this->value-old)<=__float_epsilon[0])SuppressKeySound();return 1;}case 0x125:{int index=(int)((0.005f)+(float)(rate-1)*(old-minimum)/(maximum-minimum));float value=minimum+(float)(index-1)*(maximum-minimum)/(float)(rate-1);if(value<minimum)value=minimum;if(value>maximum)value=maximum;*this->value=value;if(ObservedAbsDecision(*this->value-old)<=__float_epsilon[0])SuppressKeySound();return 1;}case 0x126:if(((ChoiceWindowPrefix*)window)->depth>1){UpdateWindowMenuSelection(window);return 1;}break;case 0x128:if(((ChoiceWindowPrefix*)window)->depth>1){UpdateMenuSelection(window);return 1;}break;}return 0;}
void Slider::Slot4C(int x, int y) {
  FloatSliderPrefix *f = (FloatSliderPrefix *) (this);
  if (f->dragging && CheckHitAreaBounds(this, x, y))
  {
    float raw = f->minimum + ((((float) (x - f->oldX)) * (f->maximum - f->minimum)) / ((float) (f->oldWidth - (f->oldWidth / f->rate))));
    int steps = f->rate - 1;
float snapped=(float)(int)((0.005f)+(float)steps*(raw-f->minimum)/(f->maximum-f->minimum));float value=f->minimum+snapped*(f->maximum-f->minimum)/(float)steps;
    if (value < f->minimum)
    {
      value = f->minimum;
    }
    if (value > f->maximum)
    {
      value = f->maximum;
    }
    *f->value = value;
  }
}
int CheckHitAreaBounds(UIWidget* self,int x,int y){HitAreaPrefix* f=(HitAreaPrefix*)self;int result=0,insideY=0,insideX=0;if(x>=f->x-20&&x<f->x+f->width+20)insideX=1;if(insideX&&y>=f->y-20)insideY=1;if(insideY&&y<f->y+f->height+20)result=1;return result;}
void Slider::Slot24(void* context) {SetCurrentCanvas(reinterpret_cast<gxCanvas*>(context));UIWidget::Slot24(context);int top,left;int span=Slot78()-11;int fill;int selected=0;fill=(int)((float)span*(*value-minimum)/(maximum-minimum));if(focus&&*focus==token)selected=1;top=this->top;left=this->left;int width=Slot78();fn_80228DC4((ObservedClipPrefix*)context,background,left,top,width,selected);fn_80228DC4((ObservedClipPrefix*)context,marker,this->left+5,this->top+5,fill,selected);}
void Slider::Slot28(void) {FloatSliderPrefix* f=(FloatSliderPrefix*)this;int span=Slot78()-11;int fill;int selected=0;fill=(int)((float)span*(*f->value-f->minimum)/(f->maximum-f->minimum));if(f->focus&&*f->focus==f->token)selected=1;float width=(float)Slot78();float height=(float)(bottom-top);float x=(float)(left-gLayoutWidth/2),y=(float)(gLayoutHeight/2-top);DrawImageWithParams(f->background,selected,x,y,(0.0f),width,height);DrawCroppedImage(f->marker,selected,x,y,(0.0f),(float)fill,height,(0.0f),(0.0f),(float)fill/width,(1.0f));}
SimpleSlider::SimpleSlider(WidgetDesc* desc,float* value,int divisions,float minimum,float maximum) : UIWidget(desc->x,desc->y,desc->x+desc->dx,desc->y+desc->dy,0) {SteppedFloatPrefix* f=(SteppedFloatPrefix*)this;f->value=value;f->minimum=minimum;f->maximum=maximum;f->step=(maximum-minimum)/(float)divisions;f->image=gxGetImage("slider2.img");f->focus=0;f->token=MakeWidgetToken(desc->x,desc->y);f->nextTime=GetElapsedSeconds()-(0.3f);f->previousTime=f->nextTime;}
SimpleSlider::~SimpleSlider(void) {ReleaseImage((void*)((WidgetFragment*)this)->label);}
void SimpleSlider::Slot28(void) {int previousFrame;
 int nextFrame;
 gArtSet* previousArrow;
 gArtSet* nextArrow;
 float nextX;
 float fraction;
 float height;
 float filledWidth;
 SteppedFloatPrefix* f=(SteppedFloatPrefix*)this;
 if(f->value)fraction=(*f->value-f->minimum)/(f->maximum-f->minimum);
 else fraction=(1.0f);
 float x=0.0f,y=0.0f;
 CalculateScreenPosition(&x,&y,left,top);
 float width=(float)Slot78();
 height=(float)(bottom-top);
 filledWidth=fraction*(float)GetImageWidth(f->image);
 float imageHeight=(float)GetImageHeight(f->image);
 previousFrame=0;
 if(f->focus&&*f->focus==f->token)previousFrame=1;
 DrawCroppedImage(f->image,previousFrame,x+0.5f*(width-(float)GetImageWidth(f->image)),y+(imageHeight-height)/2.0f,(0.0f),filledWidth,imageHeight,(0.0f),(0.0f),fraction,(1.0f));
 
previousArrow=static_cast<gArtSet*>(GetBlinkerArt(0));
 nextArrow=static_cast<gArtSet*>(GetBlinkerArt(1));
 {bool previousSelected;
 {int* focus=f->focus;
 previousSelected=false;
 if(focus){if(*focus==f->token)previousSelected=true;
 }}if(previousSelected){float now=GetElapsedSeconds();
 if((0.3f)+f->previousTime>now)previousFrame=2;
 else previousFrame=1;
 }else previousFrame=0;
 }bool nextSelected=false;
 if(f->focus&&*f->focus==f->token)nextSelected=true;
 if(nextSelected){float now=GetElapsedSeconds();
 if((0.3f)+f->nextTime>now)nextFrame=2;
 else nextFrame=1;
 }else nextFrame=0;
 
float previousOffset=ObservedArrowOffset(&f->previousTime),nextOffset=ObservedArrowOffset(&f->nextTime);
 previousOffset=(x-GetPictureWidth(previousArrow,previousFrame))-previousOffset;
 nextX=x+width;
 nextX=nextOffset+nextX;
 u32 previousColor=0xffffffffu,nextColor=0xffffffffu;
 if(fraction<=__float_epsilon[0])previousColor=ObservedArrowColor(&f->previousTime);
 if(fraction>=(1.0f)-__float_epsilon[0])nextColor=ObservedArrowColor(&f->nextTime);
 
if(previousArrow){float arrowWidth=GetPictureWidth(previousArrow,previousFrame);
 float arrowHeight=GetArtHeight(previousArrow,previousFrame);
 DrawArtPictureRect(previousArrow, previousOffset, y+(arrowHeight-height)/2.0f, (0.0f), arrowWidth, arrowHeight, previousFrame, previousColor);
 }if(nextArrow){float arrowWidth=GetPictureWidth(nextArrow,nextFrame);
 float arrowHeight=GetArtHeight(nextArrow,nextFrame);
 DrawArtPictureRect(nextArrow, nextX, y+(arrowHeight-height)/2.0f, (0.0f), arrowWidth, arrowHeight, nextFrame, nextColor);
 }}
int SimpleSlider::Slot64(int key) {SteppedFloatPrefix* f=(SteppedFloatPrefix*)this;if(!f->focus||*f->focus!=f->token)return 0;switch(key){case 0x127:if(f->value&&*f->value!=f->maximum){f->nextTime=GetElapsedSeconds();*f->value=InlineWidgetMinimum(*f->value+f->step,f->maximum);}break;case 0x125:if(f->value&&*f->value!=f->minimum){f->previousTime=GetElapsedSeconds();*f->value=InlineWidgetMaximum(*f->value-f->step,f->minimum);}break;case 0x126:if(((ChoiceWindowPrefix*)window)->depth>1){UpdateWindowMenuSelection(window);UpdateUIPulse(0);}else return 0;break;case 0x128:if(((ChoiceWindowPrefix*)window)->depth>1){UpdateMenuSelection(window);UpdateUIPulse(0);}else return 0;break;default:return 0;}return 1;}
void SimpleSlider::Slot14(void) {if(fn_80129BC4(this)){Bound258* f=(Bound258*)this;f->focus=UpdateMenuEntries(window,f->token,this);AddWidgetNotify(this,1,f->focus,4);}}
IntSlider::IntSlider(int x,int y,int width,int height,int* value,int minimum,int maximum) : UIWidget(x,y,x+width,y+height,0), value(value) {SliderFullPrefix* f=(SliderFullPrefix*)this;f->minimum=minimum;f->maximum=maximum;AddWidgetNotify(this,0,value,4);f->background=gxGetImage("slider1.img");f->marker=gxGetImage("slider2.img");if(f->background){int height=GetImageHeight(f->background);int width=Slot78();SetWidgetSize(this,width,height);}f->dragging=0;f->focus=0;f->token=MakeWidgetToken(x,y);}
IntSlider::~IntSlider(void) {PairImage248* f=(PairImage248*)this;ReleaseImage(f->first);ReleaseImage(f->second);}
void IntSlider::Slot14(void) {if(fn_80129BC4(this)){focus=UpdateMenuEntries(window,token,this);AddWidgetNotify(this,1,focus,4);}}
int IntSlider::Slot64(int key) {if(!focus)return 0;if(token!=*focus)return 0;switch(key){case 0x127:if(*value<maximum-1)++*value;else SuppressKeySound();return 1;case 0x125:if(*value>minimum)--*value;else SuppressKeySound();return 1;case 0x126:if(((ChoiceWindowPrefix*)window)->depth>1){UpdateWindowMenuSelection(window);return 1;}break;case 0x128:if(((ChoiceWindowPrefix*)window)->depth>1){UpdateMenuSelection(window);return 1;}break;}return 0;}
void IntSlider::Slot3C(int x, int unused) {dragging=1;int left=this->left;int minimum=this->minimum;int track=Slot78()-10;int value=minimum+(maximum-minimum)*(x-left-5)/track;if(value<minimum)value=minimum;value=ClampToExclusiveMaximum(maximum,value);*this->value=value;}
void IntSlider::Slot40(int x, int y) {((RowInputDispatch*)this)->Slot4c(x,y);((PrefixFlag258*)this)->value=0;}
void IntSlider::Slot4C(int x, int y) {if(((PrefixFlag258*)this)->value)((PointerEventDispatch*)this)->Slot3c(x,y);}
void IntSlider::Slot24(void* context) {int top,left;SetCurrentCanvas(reinterpret_cast<gxCanvas*>(context));int span=Slot78()-11;int fill=(span*(*value-minimum))/(maximum-minimum-1);int selected=0;if(focus&&*focus==token)selected=1;top=this->top;left=this->left;int width=Slot78();fn_80228DC4((ObservedClipPrefix*)context,background,left,top,width,selected);fn_80228DC4((ObservedClipPrefix*)context,marker,this->left+5,this->top+5,fill,selected);}
void IntSlider::Slot28(void) {float height;int span=Slot78()-11;int fill=(span*(*value-minimum))/(maximum-minimum-1);int selected=0;if(focus&&*focus==token)selected=1;float x=(float)(left-gLayoutWidth/2);float y=(float)(gLayoutHeight/2-top);height=(float)GetImageHeight(background);DrawImageWithParams(background,selected,x,y,(0.0f),(float)Slot78(),height);height=(float)GetImageHeight(marker);DrawImageWithParams(marker,selected,(5.0f)+x,y-(5.0f),(0.0f),(float)fill,height);}
void CanvasWidget::Slot24(void* context) {SetCurrentCanvas(reinterpret_cast<gxCanvas*>(context));BlitCanvasToScreen(((CanvasWidgetPrefix*)this)->canvas,left,top);}
ScrollBar::ScrollBar(int x,int y,int width,int height,void* view,int vertical) : UIWidget(x,y,x+width,y+height,0) {UIWidget* self=this;ScrollbarPrefix* f=(ScrollbarPrefix*)self;if(!vertical){f->track=gxGetImage("vscroll.img");f->marker=gxGetImage("vthumb.img");}else{f->track=gxGetImage("hscroll.img");f->marker=gxGetImage("hthumb.img");}self->Slot1C(self->left,self->top);if(!vertical){int width=GetImageWidth(f->track);SetWidgetSize(self,width,self->bottom-self->top);}else{int height=GetImageHeight(f->track);int width=self->Slot78();SetWidgetSize(self,width,height);}f->view=view;f->vertical=vertical;AddWidgetNotify(self,0,view,12);f->dragging=0;}
void ScrollBar::Slot3C(int x, int y) {
 DragViewportPrefix* f=(DragViewportPrefix*)this;f->dragging=1;float ratio;
 if(f->direction==0){
 ObservedListViewport* view=f->state;int top=this->top;ratio=(float)(bottom-top)/(float)view->total;
 int start=view->start;int low=top+(int)(ratio*(float)start)+5;int high=top+(int)(ratio*(float)(start+view->page))-5;
 if(y>=low&&y<=high){f->grabY=(int)(ratio*(float)start)-y;}
 else {if(y<low){int position=(int)((float)start-((1.0f)/ratio)*(float)(high-low+5));SetListViewportValue(position,view);}
 else {int position=(int)(AddScroll358((float)start,((1.0f)/ratio)*(float)(high-low+5)));SetListViewportValue(position,view);}f->dragging=0;}
 }else{
 int total=f->state->total;int width=Slot78();ObservedListViewport* view=f->state;
 ratio=(float)width/(float)total;int start=view->start;int left=this->left;int low=left+(int)(ratio*(float)start)+5;int high=left+(int)(ratio*(float)(start+view->page))-5;
 if(x>=low&&x<=high){f->grabX=(int)(ratio*(float)start)-x;}
 else {if(x<low){int position=(int)((float)start-((1.0f)/ratio)*(float)(high-low+5));SetListViewportValue(position,view);}
 else {int position=(int)(AddScroll358((float)start,((1.0f)/ratio)*(float)(high-low+5)));SetListViewportValue(position,view);}f->dragging=0;}
 }
}
void ScrollBar::Slot4C(int x, int y) {
 DragViewportPrefix* f=(DragViewportPrefix*)this;
 if(f->dragging){
 if(f->direction==0){
 ObservedListViewport* state=f->state;
 int value=(int)(((float)state->total/(float)(bottom-top))*(float)(y+f->grabY));
 state->start=value;if(value>state->total-state->page)state->start=state->total-state->page;if(state->start<0)state->start=0;
 }else{
 int total=f->state->total;float ratio=(float)total/(float)Slot78();ObservedListViewport* state=f->state;int value=(int)(ratio*(float)(x+f->grabX));
 state->start=value;if(value>state->total-state->page)state->start=state->total-state->page;if(state->start<0)state->start=0;
 }
 }
}
void ScrollBar::Slot40(int, int) {
 ((PrefixFlag250*)this)->value=0;}
void ScrollBar::Slot24(void* context) {
  int imageExtent;

  int trackWidth;

  DragViewportPrefix *f = (DragViewportPrefix *) ((WidgetFragment*)this);

  SetCurrentCanvas(reinterpret_cast<gxCanvas*>(context));

  if (f->direction == 0)
  {
    fn_80228E80((ObservedClipPrefix *) context, f->first, ((WidgetFragment*)this)->left, ((WidgetFragment*)this)->top, ((WidgetFragment*)this)->bottom - ((WidgetFragment*)this)->top, 0);

  }
  else
  {
    int y=((WidgetFragment*)this)->Top();

    int x=((WidgetFragment*)this)->Left();

    int width = ((WidgetDispatch*)((WidgetFragment*)this))->Slot78();

    fn_80228DC4((ObservedClipPrefix *) context, f->first, x, y, width, 0);

  }
  int total=f->state->Total();

  if (f->state->page < total)
  {
  if (f->direction == 0) { int left;
 int right;
 int top;
 int bottom;
 int x=((WidgetFragment*)this)->Left();
 left = x + 1;
 float ratio = ((float) (((WidgetFragment*)this)->bottom - ((WidgetFragment*)this)->top)) / ((float) total);
 trackWidth = ((WidgetDispatch*)((WidgetFragment*)this))->Slot78();
 int rightEdge = x + trackWidth;
 right = rightEdge - 1;
 const int& start=f->state->start;
 top=(((WidgetFragment*)this)->top + ((int) (ratio * ((float) start))))+5;
bottom=(((WidgetFragment*)this)->top + ((int) (ratio * ((float) (start + f->state->page)))))-5;
 if (((bottom - 1) > (top + 1)) && ((right - 1) > (left + 1))) { if (f->second) { void *image = f->second;
 imageExtent = GetImageWidth(f->first);
 int tw = GetImageWidth(image);
 fn_80228E80((ObservedClipPrefix *) context, f->second, left + ((imageExtent - tw) / 2), top, bottom - top, 0);
 }
else { FillCanvasRect(left, top, right, bottom, gColorGray);
 const u32 dark = gColorDarkGray;
 FillCanvasRect(left, bottom - 1, right, bottom, dark);
 FillCanvasRect(right - 1, top, right, bottom, dark);
 const u32 light = gColorWhite;
 FillCanvasRect(left, top, right, top + 1, light);
 FillCanvasRect(left, top, left + 1, bottom, light);
 } } }
else { int left;
 int right;
 int top;
 int bottom;
 int width = ((WidgetDispatch*)((WidgetFragment*)this))->Slot78();
 float ratio = ((float) width) / ((float) total);
 int start = f->state->start;
 int edge = ((WidgetFragment*)this)->bottom;
 int y=((WidgetFragment*)this)->Top();
 top = y + 1;
 bottom = edge - 1;
 int low = ((WidgetFragment*)this)->left + ((int) (ratio * ((float) start)));
 int high=((WidgetFragment*)this)->ProjectX(ratio,start+f->state->page);
 left = low + 5;
 right = high - 5;
 if (((right - 1) > (left + 1)) && ((bottom - 1) > (top + 1))) { if (f->second) { void *image = f->second;
 imageExtent = GetImageHeight(f->first);
 int th = GetImageHeight(image);
 fn_80228DC4((ObservedClipPrefix *) context, f->second, left, top + ((imageExtent - th) / 2), right - left, 0);
 }
else { FillCanvasRect(left, top, right, bottom, gColorGray);
 const u32 dark = gColorDarkGray;
 FillCanvasRect(left, bottom - 1, right, bottom, dark);
 FillCanvasRect(right - 1, top, right, bottom, dark);
 const u32 light = gColorWhite;
 FillCanvasRect(left, top, right, top + 1, light);
 FillCanvasRect(left, top, left + 1, bottom, light);
 } } } 
  }
}
void ScrollBar::Slot28(void) {
  int imageExtent;
  int trackWidth;
  DragViewportPrefix* f=(DragViewportPrefix*)((WidgetFragment*)this);
  float x=(float)(((WidgetFragment*)this)->left-(gLayoutWidth/2));
  float y=(float)((gLayoutHeight/2)-((WidgetFragment*)this)->top);
  float initialWidth=(float)((WidgetDispatch*)((WidgetFragment*)this))->Slot78();
  // Width is measured before these height reads, as in the original call sequence.
  DrawImageWithParams(f->first,0,x,y,(0.0f),initialWidth,(float)(((WidgetFragment*)this)->bottom-((WidgetFragment*)this)->top));
  int total=f->state->Total();
  if (f->state->page < total) {
    if (f->direction == 0) {
      int left;
      int right;
      int top;
      int bottom;
      int originX=((WidgetFragment*)this)->Left();
      left = originX + 1;
      float ratio = ((float) (((WidgetFragment*)this)->bottom - ((WidgetFragment*)this)->top)) / ((float) total);
      trackWidth = ((WidgetDispatch*)((WidgetFragment*)this))->Slot78();
      int rightEdge = originX + trackWidth;
      right = rightEdge - 1;
      const int& start=f->state->start;
      top=(((WidgetFragment*)this)->top + ((int) (ratio * ((float) start))))+5;
      bottom=(((WidgetFragment*)this)->top + ((int) (ratio * ((float) (start + f->state->page)))))-5;
      if (((bottom - 1) > (top + 1)) && ((right - 1) > (left + 1))) {
        if (f->second) {
          void *image = f->second;
          imageExtent = GetImageWidth(f->first);
          int tw = GetImageWidth(image);
          CalculateScreenPosition(&x,&y,left+((imageExtent-tw)/2),top);
          float imageMetric=(float)GetImageWidth(f->second);
          DrawImageWithParams(f->second,0,x,y,(0.0f),imageMetric,(float)(bottom-top));
          return;
        }
        else {
          DebugPrint("_wid: ScrollBar, no slider(thumb), using 2D Draw");
          FillCanvasRect(left, top, right, bottom, gColorGray);
          const u32 dark = gColorDarkGray;
          FillCanvasRect(left, bottom - 1, right, bottom, dark);
          FillCanvasRect(right - 1, top, right, bottom, dark);
          const u32 light = gColorWhite;
          FillCanvasRect(left, top, right, top + 1, light);
          FillCanvasRect(left, top, left + 1, bottom, light);
        }
      }
    }
    else {
      int top;
      int left;
      int bottom;
      int right;
      int width = ((WidgetDispatch*)((WidgetFragment*)this))->Slot78();
      float ratio = ((float) width) / ((float) total);
      int start = f->state->start;
      int edge = ((WidgetFragment*)this)->bottom;
      int originY=((WidgetFragment*)this)->Top();
      top = originY + 1;
      bottom = edge - 1;
      int low = ((WidgetFragment*)this)->left + ((int) (ratio * ((float) start)));
      int high=((WidgetFragment*)this)->ProjectX(ratio,start+f->state->page);
      left = low + 5;
      right = high - 5;
      if (((right - 1) > (left + 1)) && ((bottom - 1) > (top + 1))) {
        if (f->second) {
          void *image = f->second;
          imageExtent = GetImageHeight(f->first);
          int th = GetImageHeight(image);
          CalculateScreenPosition(&x,&y,left,top+((imageExtent-th)/2));
          float imageMetric=(float)GetImageHeight(f->second);
          DrawImageWithParams(f->second,0,x,y,(0.0f),(float)(right-left),imageMetric);
          return;
        }
        else {
          DebugPrint("_wid: ScrollBar, no slider(thumb), using 2D Draw");
          FillCanvasRect(left, top, right, bottom, gColorGray);
          const u32 dark = gColorDarkGray;
          FillCanvasRect(left, bottom - 1, right, bottom, dark);
          FillCanvasRect(right - 1, top, right, bottom, dark);
          const u32 light = gColorWhite;
          FillCanvasRect(left, top, right, top + 1, light);
          FillCanvasRect(left, top, left + 1, bottom, light);
        }
      }
    }
  }
}
// In these two, self is a MenuState (game/menustate.h), not a widget: its unk14, the widget it runs, sits at kind.
void MarkParentWidgetDirty(WidgetFragment* self){UIWidget* parent=(UIWidget*)self->kind;if(parent)WidgetMarkDirty(parent);}
void fn_80221EA0(WidgetFragment* self,int key,void* value,int size){AddWidgetNotify((UIWidget*)self->kind,key,value,size);}
int GetControlGroup(GroupSearchProxyNew* self){GroupSearchWordNew group=self->context->group;for(int index=0;index<32;index++){if(group==(1u<<index))return index;}GamePanic("UICustomControl::GetGroup can't find group for %x!",group);return 0;}
}  // extern "C"

// MenuState::Finish (loadscrn and the menu states call it as a member): ends the running menu with result r.
// The full class is in game/menustate.h; widgets.cpp cannot include it (its own u32 typedef clashes with
// common.h), so the member is declared here on its own. Same mangled name, same class.
class MenuState {
public:
    void Finish(int r);
};

void MenuState::Finish(int r) { SetWidgetWindowResult(r); }

extern "C" {
extern const u32 lbl_8055FBE4;
// PROVISIONAL: helper/scratch names and form, caller ownership and row walker are unproven.
// Every scratch value feeds existing geometry, selection, count or text work.
void MenuGrid::Slot24(void* context) {
    MenuSelectionPrefix* f = (MenuSelectionPrefix*)this;
    SetCurrentCanvas(reinterpret_cast<gxCanvas*>(context));
    int l = left;
    int t = this->top;
    FillCanvasRect(l, t, l + Slot78(), t + 10, lbl_8055FBE4);
    int x = left;
    int y = this->top;
    for (int col = 0; col < ((MenuTablePrefix*)f->rows)->count; col++) {
        MenuRowPrefix* row = &((MenuTablePrefix*)f->rows)->rows[col];
        MenuEntryCountPrefix* list = (MenuEntryCountPrefix*)row->handle;
        DrawCanvasText(x + 2, y + 2, row->rest, gColorBlack);
        if (col == f->row) {
            int h = (list->count + 1) * 10;
            FillCanvasRect(x, y + 10, x + 50, h + y, gColorWhite);
            for (int i = 0; i < list->count; i++) {
                if (i == f->column) {
                    FillCanvasRect(x + 1, y + 11 + i * 10, x + 49, y + 9 + (i + 1) * 10, gColorBlack);
                }
                int c = i == f->column ? lbl_8055FBF8 : gColorBlack;
                DrawCanvasText(x + 2, y + 12 + i * 10, (const char*)fn_8022D97C(list, i), c);
            }
        }
        x += 50;
    }
}

void MenuGrid::Slot3C(int x, int y) {((PrefixFlag248*)this)->value=1;((RowInputDispatch*)this)->Slot4c(x,y);WidgetMarkDirty(this);}
void MenuGrid::Slot40(int x, int y) {((RowInputDispatch*)this)->Slot4c(x,y);MenuSelectionPrefix* f=(MenuSelectionPrefix*)this;f->active=0;if(f->row>=0&&f->column>=0){MenuRecord* record=fn_8022D97C(f->rows[f->row].handle,f->column);if(!record->callback||record->callback(record->context))SetWidgetWindowResult(reinterpret_cast<int>(record->context));}f->row=-1;f->column=-1;WidgetMarkDirty(this);}
void MenuGrid::Slot4C(int x, int y) {
    MenuHitWidgetNew * self = (MenuHitWidgetNew *)this;
    int left;
    int row;
    int top;
    int column;
    int headerRow;

    if ((int) self->active != 0) {
        if ((int) self->row >= (int) self->table->count) {
            self->row = -1;
        }
        top = self->top;
        if (y < (int) (top + 0xA)) {
            headerRow = (x - self->left) / 50;
            if ((headerRow >= 0) && ((int) headerRow < (int) self->table->count)) {
                self->row = (int) headerRow;
                self->column = -1;
            }
        } else {
            row = self->row;
            if (row >= 0) {
                left = self->left;
                if ((x >= MenuBoundAddNew(row*50,left)) && (x <= MenuBoundAddNew((row+1)*50,left))) {
                    MenuHitTableNew* table=self->table;MenuHitListNew* list=table->entries[row].list;column = ((y - top) - 0xA) / 10;
                    if ((column >= 0) && ((int) column < (int) list->count)) {
                        self->column = (int) column;
                        return;
                    }
                    self->column = -1;
                    return;
                }
                self->column = -1;
            }
        }
    }
}
UIImageButton::UIImageButton(int x,int y,int kind,int dx,int dy,UIImage* child) : UIWidget(x,y,x+dx,y+dy,kind) {
 posX=x;posY=y;this->kind=kind;this->child=child;
 Slot84();}
UIImageButton::~UIImageButton(void) {delete child;}
void UIImageButton::Slot84(void) {WidgetMarkDirty(this);}
void UIImageButton::Slot1C(int x, int y) {UIWidget::Slot1C(x,y);posX=x;posY=y;}
IButton::IButton(void* context,int x,int y,int dx,int dy,UIImage* child,int (*callback)(void*),unsigned char a,unsigned char b) : UIImageButton(x,y,0,dx,dy,child) {
 CallbackPrefix* fields=(CallbackPrefix*)this;fields->context=context;fields->callback=callback;fields->flag256=a;fields->flag257=b;fields->unknown255=0;fields->active=0;}
ResourcePrefix::ResourcePrefix(const char* path, const char* t) {
 resource=gTextGetFont(path);text=t;
}
inline UIImage::~UIImage(void) {}
ResourcePrefix::~ResourcePrefix(void) {
 ReleaseGTextFont(resource);
}
void ResourcePrefix::Draw(int x, int y, int, unsigned int) {
 float a,b;CalculateScreenPosition(&a,&b,x,y);float zero=(0.0f);PrintfGText(resource,-1,9,"%s",a,b,zero,text);
}
void ResourcePrefix::Rect(int first, int second, int* left, int* top, int* right, int* bottom) {
 *left=first;*top=second;*right=first+(int)CalculateTextWidth(resource,text,(1.0f));*bottom=first+GetGTextFontHeight(resource);
}
ImagePrefix::ImagePrefix(const char* path){image=gArtGet(path);}
ImagePrefix::~ImagePrefix(void) {
 if(image)gArtForget(image);
}
void ImagePrefix::Draw(int x, int y, int unused, unsigned int p_frame) {
    int frame = p_frame;
 if(image){float zero=(0.0f);float a,b;CalculateScreenPosition(&a,&b,x,y);DrawArtPictureAtPosition(image,frame,a,b,zero);}
}
void ImagePrefix::Rect(int first, int second, int* left, int* top, int* right, int* bottom) {
 *left=first;*top=second;
 if(!image){*right=first+10;*bottom=second+10;}
 else{*right=first+(int)GetPictureWidth(image,0);*bottom=first+(int)GetArtHeight(image,0);}
}
AnimationPrefix::AnimationPrefix(const char* path,int w,int h){
 handle=gxGetImage(path);
 if(w>0&&h>0){width=(float)w;height=(float)h;}
 else{width=(float)GetImageWidth(handle);height=(float)GetImageHeight(handle);}
}
AnimationPrefix::~AnimationPrefix(void) {
 ReleaseImage(handle);
}
int AnimationPrefix::PictureCount(void) {
int result=GetImagePictureCount(handle);if(result)result=GetImagePictureCount(handle);return result;}
void AnimationPrefix::Draw(int x, int y, int unused, unsigned int p_frame) {
    u32 frame = (u32)p_frame;
 if(GetImagePictureCount(handle)){
  float zero=(0.0f);float a=zero,b=zero;CalculateScreenPosition(&a,&b,x,y);
  if(frame!=0xFFFFFFFFu){int selected=(int)frame%GetImagePictureCount(handle);DrawImageWithParams(handle,selected,a,b,zero,width,height);}
 }
}
void AnimationPrefix::Rect(int first, int second, int* left, int* top, int* right, int* bottom) {
 *left=first;*top=second;*right=*left+(int)width;*bottom=*top+(int)height;
}
int AnimationPrefix::Hit(int x, int y, int testX, int testY) {
 int bottom,right,top,left;
 Rect(x,y,&left,&top,&right,&bottom);
 return testX>=left&&testX<right&&testY>=top&&testY<bottom;
}
int AnimationPrefix::Frames(void) {
return GetImagePictureCount(handle);}
CircleList::CircleList(WidgetDesc* desc,void* context) : UIWidget(desc), context(context) {UnsignedAssetPrefix* f=(UnsignedAssetPrefix*)this;f->resource=gTextGetFont(desc->name);if(!f->resource)GamePanic("Widget CircleList: Invalid font %s",desc->name);f->mode=desc->fielda0;f->scale=(float)(u32)desc->field9c;f->elapsed=(0.2094f);}
CircleList::~CircleList(void) {ReleaseGTextFont(((UnsignedAssetPrefix*)this)->resource);}
void CircleList::Slot28(void) {
    int count;
    int i2;
    const CircularPoseTypedNew* src;
    CircularPoseTypedNew* dst;
    const char* text;
    int j;
    CircularPaintNew* self;
    int i1;
    float base;
    float total;
    float spacing;
    float scale;
    float pos;
    RotationMatrix m;
    float x;
    float y;
    char one[4];
    self = (CircularPaintNew*)this;
    count = self->list->used;
    base = -self->rate * GetElapsedSeconds();
    if (count > 0) {
        total = (0.0f);
        for (i1 = 0; i1 < count; i1++) {
            total += CalculateTextWidth(self->font, self->list->Get(i1, 0), (1.0f));
        }
        spacing = (((6.2831855f) * self->radius) - total) / (float)count;
        scale = (-6.2831855f) / (total + (spacing * (float)count));
        CalculateScreenPosition(&x, &y, self->left, self->top);
        src = GetTopUIContext();
        dst = CreateUIContext(&src->xf, src->alpha);
        pos = (0.0f);
        for (i2 = 0; i2 < count; i2++) {
            text = self->list->Get(i2, 0);
            for (j = 0; j < (int)strlen(text); j++) {
                sprintf(one, "%c", (int)(signed char)text[j]);
                dst->xf.basis = src->xf.basis;
                dst->xf.translation = src->xf.translation;
                Vec input = {x, y, 0.0f};
                ChoiceApplyOffsetNew(&dst->xf, &input);
                float angleProduct = scale * pos; Vec rotation = {0.0f, 0.0f, angleProduct + base};
                Mat3FromEuler(&m, *(const RotationVec*)&rotation);
                Mat3Mul(&dst->xf.basis, &m, &dst->xf.basis);
                AppendNodeToUIList(dst);
                DrawColoredText(one, self->font, (0.0f), self->radius, self->color, 9, (1.0f), (0.0f), (1.0f));
                PopUIContext();
                pos += CalculateTextWidth(self->font, one, (1.0f));
            }
            pos += spacing;
        }
        DeleteUIContext(dst);
    }
}
void fn_8022375C(UIWidget*);extern const float lbl_8056352C,lbl_80563530;
BottomBar::BottomBar(int x,int y,const StringList* list,int* selectedInput) : UIWidget(x,y,0,0,0), selected(selectedInput) {
  count = list->used;
  font = gTextGetFont("uifnt.gtx");
  period = 18.0f;
  scale = 1.0f;
  for (int i = 0; i < 33; i++) {
    available[i] = false;
    if (i < count) {
      int flags = 0;
      const char* label = list->Get(i, &flags);
      if ((flags & 3) != 1) {
        available[i] = true;
      }
      icons[i] = (flags >> 2) & 63;
      widths[i] = scale * CalculateTextWidth(font, label, 1.0f);
      labels[i] = label;
    } else {
      labels[i] = 0;
      widths[i] = 0.0f;
      icons[i] = -1;
    }
  }
  pulse = 0.0f;
  second = 0.0f;
  first = 0.0f;
  speed = -240.0f;
  locked = false;
  fn_8022375C(this);
}
BottomBar::~BottomBar(void) {SelectResourcePrefix* f=(SelectResourcePrefix*)this;ReleaseGTextFont(f->resource);f->resource=0;}
void BottomBar::Slot28(void) {SelectionDrawFieldsNew* f=(SelectionDrawFieldsNew*)this;float y,x,selectedX,half,shadow;x=f->scrollX;y=(float)top;y=(240.0f)-y;selectedX=f->scrollX;shadow=(2.0f);half=(0.5f);
int i;for(i=0;i<f->count;i++){if(i==*f->selected){selectedX=x;{
 float w=f->widths[i];
 x+=f->spacing+w*half;
}if(i+1<f->count){
 float w=f->widths[i+1];
 x+=w*half;
}}else{DrawColoredText(f->labels[i],f->resource,shadow+x,y-shadow,0xff000000u,12,f->scale,(0.0f),(1.0f));u32 color=GetSelectionColor(this,i);DrawColoredText(f->labels[i],f->resource,x,y,color,12,f->scale,(0.0f),(1.0f));{
 float w=f->widths[i];
 x+=f->spacing+w*half;
}if(i+1<f->count){
 float w=f->widths[i+1];
 x+=w*half;
}}}
i=*f->selected;int selected=i;
// Reconstructed unused int-to-float conversion work observed in the original.
// MWCC retains integer conversion setup/stores; the original spelling and purpose are unknown.
float screenWidth=(float)gLayoutWidth;float screenHeight=(float)gLayoutHeight;float left=selectedX-f->widths[selected]/2.0f-f->spacing/2.0f;left=4.0f+left;int textHeight=GetGTextFontHeight(f->resource);float height=(2.0f)+f->scale*(float)textHeight;float width=f->spacing+f->widths[selected];
DrawColoredQuad(0x96646464u,left,y-(2.0f),left+width,(y-height)-4.0f,(0.0f));
DrawColoredQuad(0x96282828u,left,y-(2.0f),(2.0f)+left,(y-height)-4.0f,(0.0f));
DrawColoredQuad(0x96282828u,left,y-(2.0f),left+width,y-4.0f,(0.0f));
DrawColoredQuad(0x96aaaaaau,left,(y-height)-(2.0f),left+width,(y-height)-4.0f,(0.0f));
DrawColoredQuad(0x96aaaaaau,(left+width)-(2.0f),y-(2.0f),left+width,(y-height)-4.0f,(0.0f));
DrawColoredText(f->labels[selected],f->resource,4.0f+selectedX,y-4.0f,0xff000000u,12,f->scale,(0.0f),(1.0f));u32 color=GetSelectionColor(this,selected);DrawColoredText(f->labels[selected],f->resource,(2.0f)+selectedX,y-(2.0f),color,12,f->scale,(0.0f),(1.0f));}
void fn_802235B4(UIWidget* self){SelectBooleanNavigationRelativeNew* f=(SelectBooleanNavigationRelativeNew*)self;int* value=f->selected;int selected=*value;int bounds[2]={selected+1,f->count};int step=1;for(;bounds[0]<bounds[1];bounds[0]++,step++){if(((SelectBooleanNavigationRelativeNew*)((unsigned int)f+((unsigned int)selected+(unsigned int)step)))->available[0]){*value+=step;return fn_8022375C(self);}}for(int step=selected;step>0;step--){if(((SelectBooleanNavigationRelativeNew*)((char*)f+(unsigned int)(selected-step)))->available[0]){*value-=step;return fn_8022375C(self);}}}
void UpdateNavigationSelection(UIWidget* self){NavigationPreviousNew* f=(NavigationPreviousNew*)self;int* value=f->selected;int selected=*value;for(int step=1;selected-step>=0;step++){if(((NavigationPreviousNew*)((char*)f+((unsigned int)selected-(unsigned int)step)))->available[0]){*value-=step;fn_8022375C(self);return;}}for(int step=f->count-selected-1;step>0;step--){if(((NavigationPreviousNew*)(((unsigned int)f+(unsigned int)selected)+(unsigned int)step))->available[0]){*value+=step;fn_8022375C(self);return;}}}
u32 GetSelectionColor(UIWidget* self,int index){SelectionColorPrefix* f=(SelectionColorPrefix*)self;if(f->locked)return 0xe6969696u;u32 color=0xff9f9f9fu;if(f->flags[index])color=0xffffffffu;if(index==*f->selected&&(1.0f)==f->pulse)color=0xffffd03fu;return color;}
void BottomBar::Slot7C(void) {UIWidget::Slot7C();((SelectionPrefix*)this)->pulse=(1.0f);}
void fn_8022375C(UIWidget*) {}
int BottomBar::Slot64(int key) {if(((SelectionPrefix*)this)->locked)return 0;switch(key){case 0x125:UpdateNavigationSelection(this);return 1;case 0x127:fn_802235B4(this);return 1;}return 0;}
void LockSelectionPrefix(UIWidget* self){((SelectionPrefix*)self)->locked=1;}
void UnlockSelectionPrefix(UIWidget* self){((SelectionPrefix*)self)->locked=0;}
int GetSelectionCount(UIWidget* self){return ((SelectionPrefix*)self)->count;}
int GetSelectionGroup(UIWidget* self,int index){return ((SelectionPrefix*)self)->icons[index];}
BarTab::BarTab(int x,int y,void* model,int* watched) : BottomBar(x,y,(const StringList*)model,watched), watched(watched) {if(watched)AddWidgetNotify(this,0,watched,4);AddWidgetNotify(this,1,fn_80216708(),1);}
void BarTab::Slot0C(void) {Slot74(2,0);UnlockSelectionPrefix(this);ResetMenuCursor(window);}
void BarTab::Slot74(int mode, void*) {void* window;for(int i=0;i<GetSelectionCount(this);i++){if(i==*watched){float duration=mode==2?(0.0f):(0.3f);window=this->window;int item=GetSelectionGroup(this,i);ShowWindowGroup(window,item,duration);}else{float duration=mode==2?(0.0f):(0.3f);window=this->window;int item=GetSelectionGroup(this,i);HideWindowGroup(window,item,duration);}}WidgetMarkDirty(this);}
int BarTab::Slot64(int key) {if(*fn_80216708()){switch(key){case 0x127:fn_802235B4(this);return 1;case 0x125:UpdateNavigationSelection(this);return 1;}}return UIWidget::Slot64(key);}
void BarTab::Slot28(void) {if(*fn_80216708())UnlockSelectionPrefix(this);else LockSelectionPrefix(this);BottomBar::Slot28();}
int BarTab::Slot68(void) {return 1;}
MenuImage::MenuImage(WidgetDesc* desc, void* context) : UIWidget(desc) {ImageDescriptorPrefix* f=(ImageDescriptorPrefix*)this;CalculateScreenPosition(&f->x,&f->y,desc->x,desc->y);f->value=desc->field9c;const char* name=(const char*)desc+0x40;if(name)f->image=gxGetImage(name);else f->image=0;f->width=(float)desc->dx;f->height=(float)desc->dx;f->alpha=(1.0f);f->asset=CreateIdentityUIContext();f->context=context;}
MenuImage::~MenuImage(void) {TwoCleanupPrefix* f=(TwoCleanupPrefix*)this;if(f->image)ReleaseImage(f->image);f->image=0;DeleteUIContext(f->asset);}
void MenuImage::Slot28(void) {
 ImageAlphaPrefix* f=(ImageAlphaPrefix*)this;f->asset->alpha=(1.0f)-f->blend;float zero=(0.0f);if(f->asset->alpha>zero&&f->image){FullDrawStatePrefix scope;const UIContext* context=GetTopUIContext();CombineUIContexts(&scope,f->asset,context);AppendNodeToUIList(&scope);DrawImageWithParams(f->image,0,f->x,f->y,zero,f->width,f->height);PopUIContext();}}
void MenuImage::Slot7C(void) {
 TweenPrefix* f=(TweenPrefix*)this;if(f->selected==f->state[3])f->blend=(0.0f);else f->blend=(1.0f);UIWidget::Slot7C();}
MovieWidget::MovieWidget(WidgetDesc* desc,const char* name) : UIWidget(desc) {LargeImage355* f=(LargeImage355*)this;f->name=0;f->flag=0;f->resource=-2;f->image=0;
 if(!IsWidescreen()&&Slot78()>600&&bottom-this->top>460){
 int left=gScreenWidth/2+Round355(1.3333333f*(float)(this->left-gScreenWidth/2));
 int top=gScreenHeight/2+Round355((float)(this->top-gScreenHeight/2));
 int width=Round355(1.3333333f*(float)Slot78());
 int height=Round355((float)(bottom-this->top));
 this->left=left;this->top=top;right=left+width;bottom=top+height;
 }
 CalculateScreenPosition(&f->x,&f->y,this->left,this->top);f->width=(float)Slot78();f->height=(float)(bottom-this->top);
 if(name)f->name=name;else f->name=desc->name;bool flag=desc->fielda4!=0;f->frame=0;f->flag=flag;}
MovieWidget::~MovieWidget(void) {RenderPrefix* f=(RenderPrefix*)this;if(f->resource)FreeMovieInfo(f->resource);}
void MovieWidget::Slot7C(void) {UIWidget::Slot7C();RenderRequestPrefix* f=(RenderRequestPrefix*)this;if(!f->resource){if(f->name){f->resource=OpenMoviePlayInfo(f->name,!f->notify);if(!f->resource&&f->notify){if(!f->callback||f->callback(f->context))SetWidgetWindowResult(reinterpret_cast<int>(f->context));}}}else{if(f->notify&&fn_802ED040(f->resource)){if(!f->callback||f->callback(f->context))SetWidgetWindowResult(reinterpret_cast<int>(f->context));}if(f->name&&!fn_802ECF90(f->resource,f->name)){FreeMovieInfo(f->resource);DebugPrint("MovieWidget: loading '%s'",f->name);f->resource=OpenMoviePlayInfo(f->name,!f->notify);}}if(f->resource)fn_802ECFEC(f->resource);}
void MovieWidget::Slot80(void) {UIWidget::Slot80();RenderPrefix* f=(RenderPrefix*)this;if(f->resource)fn_802ECFEC(f->resource);}
void MovieWidget::Slot28(void) {RenderPrefix* f=(RenderPrefix*)this;if(f->resource)RenderMovieInfo(f->resource,f->x,f->y,f->w,f->h);}
DynamicLoadBackground::DynamicLoadBackground(WidgetDesc* desc) : UIWidget(desc) {RenderPrefix* f=(RenderPrefix*)this;CalculateScreenPosition(&f->x,&f->y,desc->x,desc->y);f->w=(float)desc->dx;f->h=(float)desc->dy;char path[256];sprintf(path,"*uibig.res/%s",desc->name);f->resource=gxGetImage(path);if(!f->resource)DebugPrint("Couldn't load the image %s",path);}
DynamicLoadBackground::~DynamicLoadBackground(void) {RenderPrefix* f=(RenderPrefix*)this;if(f->resource)ReleaseImage(f->resource);f->resource=0;}
void DynamicLoadBackground::Slot28(void) {
 RenderPrefix* f=(RenderPrefix*)this;if(f->resource)DrawImageWithParams(f->resource,0,f->x,f->y,(0.0f),f->w,f->h);}
FadeButton::FadeButton(void* context, WidgetDesc* desc, int (*callback)(void*) , int* frame) : UIWidget(desc) {ToggleImagePrefix* f=(ToggleImagePrefix*)this;CalculateScreenPosition(&f->x,&f->y,desc->x,desc->y);f->width=(float)desc->dx;f->height=(float)desc->dy;f->active=0;f->pressed=0;f->mode=(u32)desc->field9c>>31;float alpha;if(f->mode==0)alpha=(0.0f);else alpha=(0.1f);f->blend=alpha;f->alpha=alpha;f->token=MakeWidgetToken(left,top);f->focus=0;f->callback=callback;f->context=context;f->speed=InlineWidgetAbsolute(desc->field9c);f->asset=CreateIdentityUIContext();f->scope=CreateIdentityUIContext();f->elapsed=(0.0f);f->frame=frame?*frame:0;char path[256];strcpy(path,(const char*)desc+0x40);f->image=gxGetImage(path);if(!f->image)DebugPrint("Couldn't load the image %s",path);}
FadeButton::~FadeButton(void) {ThreeCleanupPrefix* f=(ThreeCleanupPrefix*)this;if(f->image)ReleaseImage(f->image);f->image=0;DeleteUIContext(f->assetSecond);DeleteUIContext(f->assetFirst);}
void FadeButton::Slot14(void) {
 TimedFocusPrefix* f=(TimedFocusPrefix*)this;f->focus=UpdateMenuEntries(window,f->token,this);AddWidgetNotify(this,0,f->focus,4);Slot74(0,0);}
void FadeButton::Slot7C(void) {
 ToggleImagePrefix* f=(ToggleImagePrefix*)this;if(GetElapsedSeconds()<f->elapsed)f->elapsed=GetElapsedSeconds();switch(f->mode){case 0:if(f->active){float wave=(0.5f)+(0.5f)*(float)sin((float)(f->speed+1)*(GetElapsedSeconds()-f->elapsed));f->alpha=InlineWidgetMinimum((float)(f->speed+1)*(GetElapsedSeconds()-f->elapsed),wave);}else if(f->pressed){if(f->alpha<(0.005f)){f->pressed=0;f->alpha=(0.0f);}else f->alpha=InlineWidgetMaximum(f->blend-(float)(f->speed+1)*(GetElapsedSeconds()-f->elapsed),(0.0f));}break;case 1:if(f->active){float wave=0.45f+((0.1f)+0.45f*(float)sin((float)-f->speed*(GetElapsedSeconds()-f->elapsed)));f->alpha=InlineWidgetMinimum((0.1f)+(float)f->speed*(GetElapsedSeconds()-f->elapsed),wave);}else if(f->pressed){if(f->alpha<0.105000004f){f->pressed=0;f->alpha=(0.1f);}else f->alpha=InlineWidgetMaximum(f->blend-(float)f->speed*(GetElapsedSeconds()-f->elapsed),(0.1f));}break;}UIWidget::Slot7C();}
void FadeButton::Slot74(int, void*) {
 TimedFocusPrefix* f=(TimedFocusPrefix*)this;if(!f->active&&f->token==*f->focus){f->inactive=0;f->active=1;}else if(f->active&&f->token!=*f->focus){f->active=0;f->inactive=1;}f->stamp=GetElapsedSeconds();f->previous=f->value;}
void FadeButton::Slot28(void) {
 ToggleImagePrefix* f=(ToggleImagePrefix*)this;if(f->image){if(!enabled)f->asset->alpha=(0.5f);else if(f->active)f->asset->alpha=f->alpha;else f->asset->alpha=f->mode==1?(1.0f):(0.0f);CombineUIContexts(f->scope,GetTopUIContext(),f->asset);AppendNodeToUIList(f->scope);int frame,height;height=bottom-top;frame=f->frame%GetImagePictureCount(f->image);DrawImageWithParams(f->image,frame,f->x,f->y,(0.0f),(float)Slot78(),(float)height);PopUIContext();}}
int FadeButton::Slot64(int key) {
 ToggleImagePrefix* f=(ToggleImagePrefix*)this;if(!f->focus)return 0;if(f->token!=*f->focus)return 0;switch(key){case 13:if(f->callback&&!f->callback(f->context))return 1;SetWidgetWindowResult(reinterpret_cast<int>(f->context));return 1;case 0x126:UpdateWindowMenuSelection(window);return 1;case 0x128:UpdateMenuSelection(window);return 1;}return 0;}
int FadeButton::Slot6C(int key) {
 int* focus=(int*)((WidgetFragment*)this)->unknown258;if(focus&&(int)((WidgetFragment*)this)->label!=*focus)return 0;return key==13||(unsigned int)key==0x126||(unsigned int)key==0x128;}
TextBox::TextBox(int context, WidgetDesc* desc) : UIWidget(desc) {ResourceTextPrefix* f=(ResourceTextPrefix*)this;strcpy(f->text,"");f->localized=0;switch(desc->fielda0){case 0:f->localized=1;strcpy(f->text,"");break;case 1:{int second=RandomIntInRange(1,1,8);int first=RandomIntInRange(1,0x42,0x45);sprintf(f->text,"Continued on %c%d",first,second);break;}}if(context)f->context=context;else f->context=(int)GetLocalizedString((const char*)desc+0x20);f->resource=gTextGetFont((const char*)desc+0x40);f->style=desc->style90;f->flags=desc->flags;f->scale=desc->scale/(float)GetGTextFontHeight(f->resource);f->owned=0;f->asset=0;float x,y,z;memcpy(&x,(const char*)desc+0xa4,4);memcpy(&y,(const char*)desc+0xa8,4);memcpy(&z,(const char*)desc+0xac,4);if(!(ObservedAbsDecision(x)<=__float_epsilon[0]&&ObservedAbsDecision(y)<=__float_epsilon[0]&&ObservedAbsDecision(z)<=__float_epsilon[0]))InitTextBoxRotation(this,x,y,z);}
TextBox::~TextBox(void) {AssetFormatPrefix* f=(AssetFormatPrefix*)this;if(f->owned)DeleteUIContext(f->asset);ReleaseGTextFont(f->resource);f->resource=0;f->first=0;strcpy(f->text,"");}
void InitTextBoxRotation(UIWidget* self,float x,float y,float z){ResourceTextPrefix* f=(ResourceTextPrefix*)self;f->owned=1;f->asset=CreateIdentityUIContext();Vec rotation={RotationScale360((0.017453292f),x),RotationScale360((0.017453292f),y),RotationScale360((0.017453292f),z)};RotationMatrix matrix;RotationMatrix* target=&f->asset->xf.basis;Mat3FromEuler(&matrix,*(const RotationVec*)&rotation);Mat3Mul(target,&matrix,target);}
extern "C" void DrawTextJustified(const char*,GTextFont*,unsigned int,int,float,float,float,float,float,float);
static inline const char* NextResourceTextGlyphNew(const char* p){const unsigned char* u=(const unsigned char*)p;if((*u&0xf0)==0xe0)return p+3;if((*u&0xe0)==0xc0)return p+2;return p+1;}
// NonMatching: text origin uses F24 instead of the original F25 (four instruction words).
/* Helper name unproven */
struct ResourceOrigin{double y;};
void TextBox::Slot28(void) {


 ResourceTextPrefix* f=(ResourceTextPrefix*)this;char firstPass[512];char output[512];FullDrawStatePrefix scope;
 if(f->owned){CombineUIContexts(&scope,f->asset,GetTopUIContext());AppendNodeToUIList(&scope);}
 float width=(float)Slot78();int top=this->top;float height=(float)(bottom-top);const char* text=(const char*)f->context;strlen((const char*)text);
 float left=(float)this->left;ResourceOrigin origin;origin.y=(float)top;
 if(f->flags&16){int lines=0;while(*text){++lines;const char* begin=text;memset(firstPass,0,512);char* destination=firstPass;
  do{const char* next=NextResourceTextGlyphNew(text);int n=next-text;for(int i=0;i<n;i++)*destination++=*text++;}while(f->scale*CalculateTextWidth(f->resource,firstPass,(1.0f))<width&&*text&&*text!='\n');
  const char* end=text;if(*text){while(*text!=' '&&*text!='\n'&&text>begin)--text;}if(text<=begin)text=end;if(*text==' '||*text=='\n')++text;
 }
 origin.y=(float)origin.y+(0.5f)*(float)(bottom-this->top);int lineHeight=GetGTextFontHeight(f->resource);float fontHeight=(float)lineHeight;float scaledLineCount=((0.5f)*(float)(lines-1))*f->scale;origin.y=(float)origin.y-scaledLineCount*fontHeight;
 }
 int line=0;text=(const char*)f->context;
 while(*text){const char* begin=text;memset(output,0,512);int size=0;
  while(f->scale*CalculateTextWidth(f->resource,output,(1.0f))<width&&*text&&*text!='\n'){
   const char* next=NextResourceTextGlyphNew(text);int n=next-text;for(int i=0;i<n;i++)output[size++]=(char)*text++;
  }
  const char* end=text;int originalSize=size;if(*text){while(*text!=' '&&text!=begin&&*text!='\n'){--text;--size;}}if(text==begin){text=end;size=originalSize;}output[size]=0;if(*text==' '||*text=='\n')++text;
  for(int i=0;i<size;i++){if(output[i]=='^')output[i]=' ';}
  int screenHeight=gLayoutHeight;float projectedX=(float)gLayoutWidth/(-2.0f);float x=projectedX+left;int h=GetGTextFontHeight(f->resource);float metric=f->scale*(float)h;float y=(float)line++*metric;y=(float)origin.y+y;y=(((float)screenHeight/2.0f))-y;
  if(!f->localized&&y<((float)screenHeight/2.0f)-(height+(float)this->top)){DrawColoredText(f->text,f->resource,x+width,y,f->style,10,f->scale-(0.1f),(0.0f),(1.0f));goto finish;}
  int flags=f->flags;if(flags&4)x+=(width/2.0f);
  if(flags&2)DrawTextJustified(output,f->resource,f->style,9,x,y,f->scale,width,(0.0f),(1.0f));
  else DrawColoredText(output,f->resource,x,y,f->style,flags,f->scale,(0.0f),(1.0f));

 }
 finish:if(f->owned)PopUIContext();
}
ButtonList::ButtonList(RollingListData* list,WidgetDesc* desc) : UIWidget(desc), list(list) {RollingListFullPrefix* f=(RollingListFullPrefix*)this;f->resource=gTextGetFont("uifnt.gtx");f->count=InlineIntegerMinimum(InlineIntegerMaximum(desc->field9c,1),3);f->x=(float)gLayoutWidth/(-2.0f);f->x+=(float)left;f->y=(float)gLayoutHeight/2.0f-(float)top;f->lineHeight=(5.0f)+(float)GetGTextFontHeight(f->resource);f->period=f->lineHeight*(float)f->list->count;f->upper=f->y+(0.5f)*f->period;f->lower=f->y-(0.5f)*f->period;int row=0;f->rows=(RollingRow*)operator new[](f->list->count*12,"button_info");for(int i=f->list->index;i<f->list->count;i++){f->rows[i].current=f->y-f->lineHeight*(float)row;if(f->rows[i].current<f->lower)f->rows[i].current+=f->period;float current=f->rows[i].current;f->rows[i].target=current;f->rows[i].previous=current;row++;}for(int i=0;i<f->list->index;i++){f->rows[i].current=f->y-f->lineHeight*(float)row;if(f->rows[i].current<f->lower)f->rows[i].current+=f->period;float current=f->rows[i].current;f->rows[i].target=current;f->rows[i].previous=current;row++;}f->direction=0;f->stamp=GetElapsedSeconds();f->elapsed=(0.0f);f->nextStamp=GetElapsedSeconds();f->focus=0;f->token=MakeWidgetToken(left,top);}
ButtonList::~ButtonList(void) {RollingRowsPrefix* f=(RollingRowsPrefix*)this;if(f->rows)operator delete[](f->rows);f->rows=0;if(((RollingListFullPrefix*)this)->resource)ReleaseGTextFont(((RollingListFullPrefix*)this)->resource);((RollingListFullPrefix*)this)->resource=0;((WidgetFragment*)this)->x=0;}
void ButtonList::Slot14(void) {Bound27c* f=(Bound27c*)this;f->focus=UpdateMenuEntries(window,f->token,this);AddWidgetNotify(this,1,f->focus,4);}
void ButtonList::Slot7C(void) {UIWidget::Slot7C();}
void UpdateRollingRows(UIWidget* self){RollingInterpolationPrefix* f=(RollingInterpolationPrefix*)self;if(f->direction){float now=GetElapsedSeconds();if(f->stamp>now)f->stamp=now-0.2f;float elapsed=now-f->stamp;if(elapsed>0.2f){for(int i=0;i<f->list->count;i++){float target=f->rows[i].target;f->rows[i].current=target;f->rows[i].previous=target;}f->direction=0;}else{for(int i=0;i<f->list->count;i++){switch(f->direction){case 0:break;case 2:if(f->rows[i].target>f->rows[i].previous)f->rows[i].current=InlineWidgetInterpolate(f->rows[i].previous,f->rows[i].target,elapsed,0.2f);else if(f->rows[i].target<f->rows[i].previous){if(f->rows[i].current>f->rows[i].target)f->rows[i].current=InlineWidgetInterpolate(f->rows[i].previous,f->upper+(f->rows[i].target-f->lower),elapsed,0.2f);else if(f->rows[i].current<f->rows[i].target)f->rows[i].current=InlineWidgetInterpolate(f->lower-(f->upper-f->rows[i].previous),f->rows[i].target,elapsed,0.2f);}break;case 1:if(f->rows[i].target<f->rows[i].previous)f->rows[i].current=InlineWidgetInterpolate(f->rows[i].previous,f->rows[i].target,elapsed,0.2f);else if(f->rows[i].target>f->rows[i].previous){if(f->rows[i].current<f->rows[i].target)f->rows[i].current=InlineWidgetInterpolate(f->rows[i].previous,f->lower-(f->upper-f->rows[i].target),elapsed,0.2f);else if(f->rows[i].current>f->rows[i].target)f->rows[i].current=InlineWidgetInterpolate(f->upper+(f->rows[i].previous-f->lower),f->rows[i].target,elapsed,0.2f);}break;}if(f->rows[i].current>f->upper)f->rows[i].current-=f->period;else if(f->rows[i].current<f->lower)f->rows[i].current+=f->period;}}}}
void ButtonList::Slot28(void) {PalettePaintNew* arg0=(PalettePaintNew*)this;
    int var_r23;
    int *temp_r4;
    int temp_r0;
    int var_r14;
    unsigned int var_ctr;
    float *var_r18;
    RollingRow *temp_r16;
    const float *var_r4;
    unsigned int var_r6;
    unsigned int var_r5;
    int var_r7;
    unsigned char *var_r17;
    int temp_r21;
    int temp_r5;

    float var_f4_8;







    float var_f2;
    float var_f3;

    float var_f30;
    float var_f3_2;
    float temp_f1;
    float var_f29;
    float var_f28;
    float var_f27;
    float temp_f26;
    float temp_f25;
    float temp_f24;
    float temp_f2_2;
    float var_f5;

    float temp_f0;
    float temp_f0_2;










    UpdateRollingRows(this);
    if ((int) arg0->enabled == 0) {
        if (((float) __fabs(arg0->elapsed) <= *__float_epsilon) || (GetElapsedSeconds() < arg0->nextStamp)) {
            arg0->nextStamp = GetElapsedSeconds();
        }
        temp_f0 = arg0->elapsed + ((4.0f) * (GetElapsedSeconds() - arg0->nextStamp));
        var_f3 = (1.0f);
        var_f3=MapMinBranchNew(var_f3,temp_f0);
        var_f3=MapMaxBranchNew(var_f3,(0.001f));
        arg0->elapsed = var_f3;
        arg0->nextStamp = GetElapsedSeconds();
    } else {
        if (((float) __fabs(arg0->elapsed - (1.0f)) <= *__float_epsilon) || (GetElapsedSeconds() < arg0->nextStamp)) {
            arg0->nextStamp = GetElapsedSeconds();
        }
        temp_f0_2 = arg0->elapsed - ((4.0f) * (GetElapsedSeconds() - arg0->nextStamp));
        var_f3_2 = (0.999f);
        var_f3_2=MapMinBranchNew(var_f3_2,temp_f0_2);
        var_f3_2=MapMaxBranchNew(var_f3_2,(0.0f));
        arg0->elapsed = var_f3_2;
        arg0->nextStamp = GetElapsedSeconds();
    }


    
    
    
    
    
    

    
    
    
    
    
    
    float positions[9];PaletteFillCenters391(positions,arg0->y,arg0->lineHeight);
    
    
    
    
    float normal[9]={0.0f,0.0f,0.0f,0.0f,1.0f,0.0f,0.0f,0.0f,0.0f};
    normal[0]=PaletteNaturalLerp(0.0f,0.15f,PaletteNaturalRemap((float)arg0->count,3.0f,4.0f));
    normal[1]=PaletteNaturalLerp(0.0f,0.15f,PaletteNaturalRemap((float)arg0->count,2.0f,3.0f));
    normal[2]=PaletteNaturalLerp(0.0f,0.35f,PaletteNaturalRemap((float)arg0->count,1.0f,3.0f));
    normal[3]=PaletteNaturalLerp(0.0f,0.75f,PaletteNaturalRemap((float)arg0->count,0.0f,3.0f));
    normal[5]=PaletteNaturalLerp(0.0f,0.75f,PaletteNaturalRemap((float)arg0->count,0.0f,3.0f));
    normal[6]=PaletteNaturalLerp(0.0f,0.35f,PaletteNaturalRemap((float)arg0->count,1.0f,3.0f));
    normal[7]=PaletteNaturalLerp(0.0f,0.15f,PaletteNaturalRemap((float)arg0->count,2.0f,3.0f));
    normal[8]=PaletteNaturalLerp(0.0f,0.15f,PaletteNaturalRemap((float)arg0->count,3.0f,4.0f));
    var_r23=0;
    unsigned char colorsA[9]={255,255,255,255,255,255,255,255,255};
    
    
    
    
    
    
    
    
    unsigned char colorsB[9]={255,255,255,255,128,255,255,255,255};
    
    
    
    
    
    
    
    
    float alternate[9]={0.0f,0.0f,0.0f,0.0f,1.0f,0.0f,0.0f,0.0f,0.0f};
    
    
    
    
    
    
    
    
    temp_r4 = arg0->focus;
    if ((temp_r4 != 0) && ((int) arg0->token != (int) *temp_r4)) {
        var_r23 = 1;
    }
    temp_r0 = var_r23 == 0;
    var_r18 = (temp_r0 != 0 ? &normal[0] : &alternate[0]);
    var_r17 = (temp_r0 != 0 ? &colorsA[0] : &colorsB[0]);
    var_f29 = (1.0f);
    var_r14 = 0;
    var_f30 = (0.0f);

    for(;var_r14<(int)arg0->list->first;var_r14++){
    temp_f24 = (255.0f);
    temp_f25 = (1.5f);
    var_f27 = (3.0f);
    var_f28 = (0.5f);
        temp_r16 = arg0->rows;
        temp_f1 = temp_r16[var_r14].current;
        float radiusHeight391=arg0->lineHeight;float radiusProduct391=var_f27*radiusHeight391;float bound=var_f28+radiusProduct391;
        if (!((float)PaletteAbs391(temp_f1-arg0->y) > bound)) {
            var_f4_8 = (0.0f);
            var_r4=&positions[0];var_f2=var_f4_8;var_r6=0;var_r5=0;var_r7=0;
            for(var_ctr=9;var_ctr!=0;--var_ctr){if((temp_f1<=var_r4[0])&&(temp_f1>var_r4[1])){var_f4_8=var_r18[var_r7];var_r6=var_r17[var_r7];var_f2=var_r18[var_r7+1];var_r5=var_r17[var_r7+1];break;}
var_r4++;var_r7++;}
            temp_f2_2 = (&positions[0])[var_r7];
            float highPosition391=positions[var_r7+1];var_f5 = PaletteFractionObservedNew(temp_r16[var_r14].current,temp_f2_2,highPosition391);
            temp_f26 = var_f4_8 + (var_f5 * (var_f2 - var_f4_8));
            if(var_f29 < var_f5) var_f5=var_f29;
            var_f5=(var_f5>var_f30)?var_f5:var_f30;

            temp_r21 = (int) ((float) var_r6 + (var_f5 * ((float) var_r5 - (float) var_r6)));
            temp_r5 = 0xFF - (unsigned char) temp_r21;
            {unsigned int shadowColorWord=PaletteGrayColorObservedNew(temp_r5,temp_r5,temp_r5,(int)(temp_f24*temp_f26));DrawTextScaled1(arg0->list->NameAt(var_r14), arg0->resource,shadowColorWord, 0xC, temp_f25 + arg0->x, temp_r16[var_r14].current - temp_f25, (0.0f));}
            {unsigned int foregroundColorWord=PaletteGrayColorObservedNew(temp_r21,temp_r21,temp_r21,(int)(temp_f24*temp_f26));DrawTextScaled1(arg0->list->NameAt(var_r14), arg0->resource,foregroundColorWord, 0xC, arg0->x, arg0->rows[var_r14].current, (0.0f));}
        }
    }
}
int ButtonList::Slot64(int key) {RollingActionPrefix* f=(RollingActionPrefix*)this;if(f->focus&&f->token!=*f->focus)return 0;switch(key){case 0x127:if(f->list->vertical){UpdateMenuSelection(window);return 1;}break;case 0x125:if(f->list->vertical){UpdateWindowMenuSelection(window);return 1;}break;case 0x128:((CycleList*)f->list)->Next();ScrollRollingRows(this,-1);f->direction=2;f->stamp=GetElapsedSeconds();return 1;case 0x126:((CycleList*)f->list)->Prev();ScrollRollingRows(this,1);f->direction=1;f->stamp=GetElapsedSeconds();return 1;case 13:{void* context;int(*callback)(void*)=f->list->callback;context=(void*)((CycleList*)f->list)->Value();if(!callback||callback(context))SetWidgetWindowResult(reinterpret_cast<int>(context));return 1;}}return 0;}
int ButtonList::Slot6C(int key) {Bound27c* f=(Bound27c*)this;if(f->focus&&f->token!=*f->focus)return 0;return key==13||(unsigned int)key==0x126||(unsigned int)key==0x128;}
void ScrollRollingRows(UIWidget* self,int delta){RollingRowsPrefix* f=(RollingRowsPrefix*)self;for(int i=0;i<f->list->count;i++){f->rows[i].previous=f->rows[i].current;f->rows[i].target-=f->speed*(float)delta;if(f->rows[i].target>f->upper)f->rows[i].target-=f->period;if(f->rows[i].target<f->lower)f->rows[i].target+=f->period;}}
MenuBtn::MenuBtn(void* context,int x,int y,int dx,int dy,UIImage* child,int (*callback)(void*)) : IButton(context,x,y,dx,dy,child,callback,1,0) {Bound264* f=(Bound264*)this;f->token=MakeWidgetToken(x,y);f->focus=0;}

void MenuBtn::Slot14(void) {focus=UpdateMenuEntries(window,token,this);AddWidgetNotify(this,1,focus,4);}
void MenuBtn::Slot3C(int, int) {*focus=token;}
void MenuBtn::Slot40(int, int) {if(flag18){if(!callback||callback(context))SetWidgetWindowResult(reinterpret_cast<int>(context));}}
int MenuBtn::Slot64(int key) {if(!focus)return 0;if(token!=*focus)return 0;switch(key){case 13:if(!callback||callback(context))SetWidgetWindowResult(reinterpret_cast<int>(context));return 1;case 0x126:UpdateWindowMenuSelection(window);UpdateUIPulse(0);return 1;case 0x128:UpdateMenuSelection(window);UpdateUIPulse(0);return 1;}return 0;}
int MenuBtn::Slot6C(int key) {if(focus&&token!=*focus)return 0;return key==13||(unsigned int)key==0x126||(unsigned int)key==0x128;}
int MenuBtn::Slot88(void) {SelectionActionPrefix* f=(SelectionActionPrefix*)this;if(!f->focus)return 0;int selected=f->token==*f->focus;unsigned int state;if(flag18)state=(selected!=0)+2;else state=selected!=0;if(f->child->State()==3&&state==3)state=1;if(!enabled)state=4;return state;}
RotImage::RotImage(WidgetDesc* desc) : UIWidget(desc) {CenteredImagePrefix* f=(CenteredImagePrefix*)this;f->image=gxGetImage(desc->name);if(!f->image)DebugPrint("RotImage: couldn't find image %s!",desc->name);f->asset=CreateIdentityUIContext();CalculateScreenPosition(&f->x,&f->y,left,top);f->height=(float)(bottom-top);f->width=(float)Slot78();f->asset->xf.translation.v[0]=f->x+f->width/2.0f;f->asset->xf.translation.v[1]=f->y-f->height/2.0f;f->value=desc->field9c;}
RotImage::~RotImage(void) {GXAssetImage244Prefix* f=(GXAssetImage244Prefix*)this;if(f->asset)DeleteUIContext(f->asset);f->asset=0;if(f->image)ReleaseImage(f->image);f->image=0;}
void RotImage::Slot28(void) {
 FullDrawStatePrefix scope;CenteredImagePrefix* f=(CenteredImagePrefix*)this;float time=GetElapsedSeconds();UIContext* m=f->asset;float zero=(0.0f),one=(1.0f);SetMat3Row(&m->xf.basis,0,one,zero,zero);SetMat3Row(&m->xf.basis,1,zero,one,zero);SetMat3Row(&m->xf.basis,2,zero,zero,one);SetUIVec3(&m->xf.translation,zero,zero,zero);RotationVec rotation;rotation.Set(zero, zero, SpinAngle359(f->value,time/(30.0f)));RotationMatrix matrix;RotationMatrix* target=&f->asset->xf.basis;Mat3FromEuler(&matrix,rotation);Mat3Mul(target,&matrix,target);f->asset->xf.translation.v[0]=f->x+f->width/2.0f;f->asset->xf.translation.v[1]=f->y-f->height/2.0f;if(f->image){CombineUIContexts(&scope,f->asset,GetTopUIContext());AppendNodeToUIList(&scope);DrawImageWithParams(f->image,0,-f->width/2.0f,f->height/2.0f,(0.0f),f->width,f->height);PopUIContext();}}
ControlButton::ControlButton(WidgetDesc* desc) : UIWidget(desc) {EffectImage351* f=(EffectImage351*)this;
 f->height=(float)(bottom-top);f->width=(float)Slot78();
 f->mode=desc->field9c;if(!(f->mode>=0&&f->mode<=15))DebugPrint("Invalid type for ControlButtonImg! %d",f->mode);
 if(!f->mode||f->mode==1){
 if(!lbl_8055EFBC){lbl_8055EFBC=1;DebugPrint("%s","ControlButtonImg HACK: TURNING 0 AND 1 INTO 4 AND 7; REMOVE THIS WHEN UI IS ALL UPDATED");}
 if(f->mode==0)f->mode=4;else f->mode=7;
 }
 const char* name="controlwii.art";f->image=gArtGet(name);if(!f->image)DebugPrint("ControlButtonImg: Can't find image file %s!!!",name);
 if(f->image&&CountArtSetPictures(f->image)!=15){DebugPrint("ControlButtonImg: Should be 16 images in %s, but I found %d!",name,CountArtSetPictures(f->image));gArtForget(f->image);f->image=0;}
 f->owned=0;f->matrix=0;float x,y,z;memcpy(&x,(const char*)desc+0xa4,4);memcpy(&y,(const char*)desc+0xa8,4);memcpy(&z,(const char*)desc+0xac,4);
 if(!(ObservedAbsDecision(x)<=__float_epsilon[0]&&ObservedAbsDecision(y)<=__float_epsilon[0]&&ObservedAbsDecision(z)<=__float_epsilon[0]))SetAssetRotation(this,x,y,z);
 }
ControlButton::~ControlButton(void) {EffectImage351* f=(EffectImage351*)this;if(f->owned)DeleteUIContext(f->matrix);if(f->image)gArtForget(f->image);f->image=0;}
void ControlButton::Slot28(void) {
 FullDrawStatePrefix scope;/* The context stack retains this record through drawing and pop. */SceneResourcePrefix* f=(SceneResourcePrefix*)this;if(f->owned){const UIContext* context=GetTopUIContext();CombineUIContexts(&scope,f->asset,context);AppendNodeToUIList(&scope);}CalculateScreenPosition(&f->x,&f->y,left,top);if(f->model&&f->frame>=0&&f->frame<15)DrawArtPictureRect(f->model, f->x, f->y, (0.0f), f->width, f->height, f->frame, 0xffffffffu);if(f->owned)PopUIContext();}
void SetAssetRotation(UIWidget* self,float x,float y,float z){AssetRotationPrefix* f=(AssetRotationPrefix*)self;f->owned=1;f->matrix=CreateIdentityUIContext();Vec rotation={RotationScale360((0.017453292f),x),RotationScale360((0.017453292f),y),RotationScale360((0.017453292f),z)};RotationMatrix matrix;RotationMatrix* target=&f->matrix->xf.basis;Mat3FromEuler(&matrix,*(const RotationVec*)&rotation);Mat3Mul(target,&matrix,target);}
ColorBackground::ColorBackground(WidgetDesc* desc) : UIWidget(desc) {
 TimedImage349* f=(TimedImage349*)this;
 CalculateScreenPosition(&f->x,&f->y,left,top);f->height=(float)(bottom-top);f->width=(float)Slot78();
 const char* name=(const char*)desc+0x40;f->resource=-1;if(name)f->resource=LoadTextureByName(name,0);
 if(!(f->resource!=-2&&f->resource!=-1))DebugPrint("Widget: ColorBackground can't find texture");
 f->rate=(float)(u32)desc->field9c/(10.0f);f->stamp=GetElapsedSeconds();f->asset=CreateIdentityUIContext();f->increasing=1;f->first=(0.0f);f->second=(0.0f);
 if(*(int*)((char*)desc+0xb0))f->reverse=1;else f->reverse=0;}
ColorBackground::~ColorBackground(void) {ResourceHandlePrefix* f=(ResourceHandlePrefix*)this;DeleteUIContext(f->asset);if(f->handle!=-2&&f->handle!=-1)gxForgetTexture(f->handle);f->handle=-1;}
void ColorBackground::Slot28(void) {
    UIWidget* source = this;
    TimedImageFields* image = (TimedImageFields*)source;
    RotationMatrix rotationMatrix;
    UIContext *resetPose;
    UIContext *firstPose;
    UIContext *rotationPose;
    UIContext *secondPose;
    int textureHandle;

    float blendStep;
    float increasedBlend;
    float decreasedBlend;
    float now;

    now = GetElapsedSeconds();
    textureHandle = image->textureHandle;
    if ((textureHandle != -2) && (textureHandle != -1)) {
        blendStep = (now - image->lastUpdateTime) / image->blendDuration;
        if ((int) image->blendIncreasing != 0) {
            increasedBlend = image->blend + blendStep;
            image->blend = increasedBlend;
            if (increasedBlend > (1.0f)) {
                image->blend = (1.0f);
                image->blendIncreasing = 0;
            }
        } else {
            decreasedBlend = image->blend - blendStep;
            image->blend = decreasedBlend;
            if (decreasedBlend < (0.0f)) {
                image->blend = (0.0f);
                image->blendIncreasing = 1;
            }
        }
        resetPose = image->pose;
        resetPose->xf.basis.m[0][0] = (1.0f);
        resetPose->xf.basis.m[0][1] = (0.0f);
        resetPose->xf.basis.m[0][2] = (0.0f);
        resetPose->xf.basis.m[1][0] = (0.0f);
        resetPose->xf.basis.m[1][1] = (1.0f);
        resetPose->xf.basis.m[1][2] = (0.0f);
        resetPose->xf.basis.m[2][0] = (0.0f);
        resetPose->xf.basis.m[2][1] = (0.0f);
        resetPose->xf.basis.m[2][2] = (1.0f);
        resetPose->xf.translation.v[0] = (0.0f);
        resetPose->xf.translation.v[1] = (0.0f);
        resetPose->xf.translation.v[2] = (0.0f);
        TimedImageInputVector transformInput(gLayoutWidth,gLayoutHeight);
        RotationVec translatedBeforeRotation,translatedAfterRotation;
        firstPose = image->pose;
        TransformTimedImageVector(firstPose,&transformInput,&translatedBeforeRotation);
        firstPose->xf.translation.v[0] += translatedBeforeRotation.x;
        firstPose->xf.translation.v[1] += translatedBeforeRotation.y;
        firstPose->xf.translation.v[2] += translatedBeforeRotation.z;
        if ((int) image->rotateBackward != 0) {
            image->rotationAngle -= (now - image->lastUpdateTime) / (30.0f);
        } else {
            image->rotationAngle += (now - image->lastUpdateTime) / (25.0f);
        }
        transformInput.x = (0.0f);
        transformInput.y = (0.0f);
        transformInput.z = image->rotationAngle;
        rotationPose = image->pose;
        Mat3FromEuler((RotationMatrix*)&rotationMatrix, transformInput);
        Mat3Mul(&rotationPose->xf.basis, &rotationMatrix, &rotationPose->xf.basis);
        transformInput.SetZYX((0.0f),(float)gLayoutHeight/2.0f,(float)gLayoutWidth/2.0f);
        secondPose = image->pose;
        TransformTimedImageVector(secondPose,&transformInput,&translatedAfterRotation);
        secondPose->xf.translation.v[0] += translatedAfterRotation.x;
        secondPose->xf.translation.v[1] += translatedAfterRotation.y;
        secondPose->xf.translation.v[2] += translatedAfterRotation.z;
        image->pose->alpha = (0.3f) + ((0.7f) * image->blend);
        AppendNodeToUIList(image->pose);
        DrawTexturedQuad(image->x, image->y, image->width, image->height, image->textureHandle, (0.0f), (0.0f), (1.0f), (1.0f), -1U);
        DrawTexturedQuad(image->x - (float) gLayoutWidth, image->y, image->width, image->height, image->textureHandle, (0.0f), (0.0f), (1.0f), (1.0f), -1U);
        DrawTexturedQuad(image->x, image->y - ((30.0f) + (float) gLayoutHeight), image->width, image->height, image->textureHandle, (0.0f), (0.0f), (1.0f), (1.0f), -1U);
        DrawTexturedQuad(image->x - (float) gLayoutWidth, image->y - ((30.0f) + (float) gLayoutHeight), image->width, image->height, image->textureHandle, (0.0f), (0.0f), (1.0f), (1.0f), -1U);
        PopUIContext();
    }
    image->lastUpdateTime = now;
}
void DrawTabBoxBackground(float x,float y,float width,float height){DrawColoredQuad(0x40ffffffu,x,y,x+width,y-height,(0.0f));DrawColoredQuad(0x99000000u,x,y,x+width,y-height,(0.0f));}
void DrawTabFrame(gArtSet* image,float x,float y,float width,float height){if(image){
 float offset=(0.0f);int frame=8;
 while(offset<width){float tile=GetPictureWidth(image,frame);if(tile-(1.0f)<width-offset)DrawArtPictureAtPosition(image,frame,x+offset,y,(0.0f));else{float h=GetArtHeight(image,frame);DrawArtPictureRect(image, x+offset, y, (0.0f), width-offset, h, frame, 0xffffffffu);}offset+=tile-(1.0f);frame++;if(frame>=10)frame=8;}
 offset=(0.0f);frame=10;float h=GetArtHeight(image,10);float bottom=h+(y-height);
 while(offset<width){float tile=GetPictureWidth(image,frame);if(tile-(1.0f)<width-offset)DrawArtPictureAtPosition(image,frame,x+offset,bottom,(0.0f));else DrawArtPictureRect(image, x+offset, bottom, (0.0f), width-offset, h, frame, 0xffffffffu);offset+=tile-(1.0f);frame++;if(frame>=12)frame=10;}
 float vertical=(0.0f);frame=4;
 while(vertical<height){float tile=GetArtHeight(image,frame);if(tile-(1.0f)<height-vertical)DrawArtPictureAtPosition(image,frame,x,y-vertical,(0.0f));else{float w=GetPictureWidth(image,frame);DrawArtPictureRect(image, x, y-vertical, (0.0f), w, height-vertical, frame, 0xffffffffu);}vertical+=tile-(1.0f);frame++;if(frame>=6)frame=4;}
 float rightOffset=(0.0f);frame=4;float right=(x+width)-GetPictureWidth(image,4);
 while(rightOffset<height){float tile=GetArtHeight(image,frame);if(tile-(1.0f)<height-rightOffset)DrawArtPictureAtPosition(image,frame,right,y-rightOffset,(0.0f));else{float w=GetPictureWidth(image,frame);DrawArtPictureRect(image, right, y-rightOffset, (0.0f), w, height-rightOffset, frame, 0xffffffffu);}rightOffset+=tile-(1.0f);frame++;if(frame>=8)frame=6;}
 DrawArtPictureAtPosition(image,0,x-(2.0f),(2.0f)+y,(0.0f));
 float w=GetPictureWidth(image,1);DrawArtPictureAtPosition(image,1,((2.0f)+(x+width))-w,(2.0f)+y,(0.0f));
 float cornerY=(y-height-(2.0f))+GetArtHeight(image,2);DrawArtPictureAtPosition(image,2,x-(2.0f),cornerY,(0.0f));
 y=(y-height-(2.0f))+GetArtHeight(image,3);w=GetPictureWidth(image,3);DrawArtPictureAtPosition(image,3,((2.0f)+(x+width))-w,y,(0.0f));
 }}
void DrawTabBox(gArtSet* self,float x,float y,float width,float height){DrawTabBoxBackground(x,y,width,height);DrawTabFrame(self,x,y,width,height);}
TabBox::TabBox(WidgetDesc* desc) : UIWidget(desc) {gArtSet* image=gArtGet("tab_box.art");((ArtImage244Prefix*)this)->image=image;if(!image)DebugPrint("TabItemBox: unable to load box artwork");}
TabBox::~TabBox(void) {ArtImage244Prefix* f=(ArtImage244Prefix*)this;if(f->image)gArtForget(f->image);f->image=0;}
void TabBox::Slot28(void) {
 float x,y;CalculateScreenPosition(&x,&y,left,top);float width=(float)Slot78();DrawTabBox(((ArtImage244Prefix*)this)->image,x,y,width,(float)(bottom-top));}
TopTabDisplay::TopTabDisplay(void* first,WidgetDesc* desc,void* second) : UIWidget(desc), first(first) {ThreeResourcePrefix* f=(ThreeResourcePrefix*)this;f->second=second;f->flag=*(const int*)((const char*)desc+0xb0)==1;f->resource=gTextGetFont("uifnt.gtx");if(!f->resource)DebugPrint("TopTabDisplay: unable to load font");f->image=gArtGet("top_tab.art");if(!f->image)DebugPrint("TopTabDisplay: unable to load tab artwork");f->overlay=gArtGet("tab_box.art");if(!f->overlay)DebugPrint("TabItemBox: unable to load box artwork");}
TopTabDisplay::~TopTabDisplay(void) {TripleResourcePrefix* f=(TripleResourcePrefix*)this;if(f->resource)ReleaseGTextFont(f->resource);f->resource=0;if(f->first)gArtForget(f->first);f->first=0;if(f->second)gArtForget(f->second);f->second=0;}
// Observed tabs drawing view only; not a complete class or allocation-size claim.
struct NameTabsPaintShared {void* vtable;int left,top,right,bottom,kind;unsigned char flag18,flag19,shown,enabled;char gap1c[0x228];unsigned char fixedOrigin;char gap245[3];NameList* list;const char* title;GTextFont* font;gArtSet* frame;gArtSet* panel;};
static inline const char* NameTabsTitleShared(const NameTabsPaintShared* f,int selected){if(f->title)return f->title;return f->list->Name(selected);}
// NonMatching: current clean draw remains26 original-address instruction words off.
void TopTabDisplay::Slot28(void) {
 float bottom;
 float firstWidth;
 float lastWidth;
 float frameHeight;
 float negativeHeight;
 float x;
 float y;
 float nextX;
 float measured;
 float width;
 float rowY;
 float textX;
 float textY;
 float left;
 float available;
 float panelY;
 float leftWidth;
 float rightWidth;
 float capWidth;
 float bodyWidth;
 float bodyHeight;
 float titleX;

 NameTabsPaintShared* const f=(NameTabsPaintShared*)this;
 if(!f->font || !f->frame || !f->panel)return;
 firstWidth = GetPictureWidth(f->frame,0);
 lastWidth = GetPictureWidth(f->frame,2);
 frameHeight = GetArtHeight(f->frame,1);
 int selected=f->list->Unk44();
 negativeHeight = -frameHeight;
 x = (-259.0f);
 y = (207.0f);
 if(!f->fixedOrigin){CalculateScreenPosition(&x,&y,f->left,f->top);x-=(-32.0f);y-=negativeHeight;}
 int count=f->list->Count();
 nextX = (2.0f)+x;
 bool multiple=count>1;
 if(multiple){
  for(int index=0;index<count;index++){
   bool active=index==selected;
   const char* text=f->list->Name(index);
   measured = CalculateTextWidth(f->font,text,(1.0f));
   width = (0.0f)>measured?(0.0f):measured;
   rowY = y;
   DrawArtPictureAtPosition(f->frame,0,nextX,rowY,(0.0f));
   nextX+=firstWidth;
   DrawArtPictureRect(f->frame, nextX, rowY, (0.0f), width, frameHeight, 1, -1U);
   textX = nextX+(width/2.0f);
   textY = rowY-(frameHeight/2.0f);
   unsigned int color=active?-1U:0xFF707070U;
   DrawColoredText(text,f->font,textX,textY,color,0x14,(1.0f),(0.0f),(1.0f));
   nextX+=width;
   DrawArtPictureAtPosition(f->frame,2,nextX,rowY,(0.0f));
   nextX+=((9.0f)+lastWidth);
  }
 }
 bottom=y+negativeHeight;
 left = (-32.0f)+x;
 int availableInteger=Slot78();
 available = (float)availableInteger;
 panelY = (y-frameHeight)-(7.0f);
 leftWidth = GetPictureWidth(f->frame,3);
 rightWidth = GetPictureWidth(f->frame,4);
 capWidth = multiple?(leftWidth+rightWidth):(0.0f);
 bodyWidth = available-capWidth;
 bodyHeight = GetArtHeight(f->frame,5);
 DrawTabBoxBackground(left,y-frameHeight,available,(float)(f->bottom-f->top));
 nextX=left;
 if(multiple){DrawArtPictureAtPosition(f->frame,3,left,panelY,(0.0f));nextX=left+leftWidth;}
 DrawArtPictureRect(f->frame, nextX, panelY, (0.0f), bodyWidth, bodyHeight, 5, -1U);
 titleX = nextX+((0.5f)*bodyWidth);
 const char* title=NameTabsTitleShared(f,selected);
 DrawColoredText(title,f->font,titleX,((5.0f)+panelY)-((0.5f)*bodyHeight),-1U,0x14,(1.2f),(0.0f),(1.0f));
 if(multiple){nextX+=bodyWidth;DrawArtPictureAtPosition(f->frame,4,nextX,panelY,(0.0f));}
 DrawTabFrame(f->panel,left,bottom,available,(float)(f->bottom-f->top));
}
UISW2Movie::UISW2Movie(WidgetDesc* desc,SwfAnim* movie) : UIWidget(desc), animation(0) {
 owned=0;
 if(movie)animation=movie;
 else{animation=new("SW2Movie")SwfAnim;owned=1;}
 animation->Load((const char*)desc+0x40);
}
UISW2Movie::~UISW2Movie(void) {
 animation->Unload();if(owned)delete animation;
 animation=0;
}
void UISW2Movie::Slot28(void){animation->Draw();}
void UISW2Movie::Slot7C(void){animation->Update();}
DynoTexWidget::DynoTexWidget(WidgetDesc* desc,DynoTex* texture,int* frame) : UIWidget(desc) {
 this->texture=texture;this->frame=frame;
}
void DynoTexWidget::Slot28(void) {
 float x,y;CalculateScreenPosition(&x,&y,left,top);
int frame;if(this->frame)frame=*this->frame;else frame=0;
 if(texture){int width=Slot78();texture->Draw(frame,(int)x,(int)y,width,bottom-top);}
 else{int width=Slot78();DrawColoredQuad(0x8FAFBFCFu,x,y,x+(float)width,y-(float)(bottom-top),(0.0f));}
}
ModelWidget::ModelWidget(WidgetDesc* desc,const char* name) : UIWidget(desc), name(name), target(0) {
 owned=0;memset(lastName,0,32);
 ModelView* view=new ("def_ui_model") ModelView(desc);
 target=view;owned=1;
}

ModelWidget::ModelWidget(WidgetDesc* desc,MenuCustomView* target,const char* name) : UIWidget(desc), name(name) {
 this->target=target;owned=0;
 memset(lastName,0,32);
}
ModelWidget::~ModelWidget(void) {
 if(owned){delete target;target=0;}
}
void ModelWidget::Slot0C(void){((AdapterPrefix*)this)->target->Enter();}
void MenuCustomView::Reset(void){}
void ModelWidget::Slot7C(void){
 AdapterPrefix* fields=(AdapterPrefix*)this;
 if(fields->name&&strcasecmp(fields->lastName,fields->name)!=0){
  SafeStrCopy(fields->lastName,fields->name,32);
  fields->target->Name(fields->lastName);
 }
 UpdateViewportDimensions(this,GetUIFrameTime());
}
void ModelWidget::Slot80(void){UpdateViewportDimensions(this,GetUIFrameTime());}
void ModelWidget::Slot2C(void){((AdapterPrefix*)this)->target->Leave();}
void MenuCustomView::Unk18(void){}
void ModelWidget::Slot28(void){
Viewport saved(viewLeft,viewTop,viewRight,viewBottom);
 ClearRenderScreen(2);target->Draw();
}
void UpdateViewportDimensions(UIWidget* source, float opacity) {MapViewportReceiverNew* viewport=(MapViewportReceiverNew*)source;
    MapRendererNew *renderer;
    float scaledWidth;
    float scaledHeight;
    float roundedWidth;
    float roundedHeight;
    int height;
    int displayWidth;
    int clippedHeight;

    int mapped_x=(int)MapScopeNew((float)gScreenWidth,(float)viewport->left,640.0f);viewport->x=MapIntegerMinNew(mapped_x,gScreenWidth-2);
    int mapped_y=(int)MapScopeNew((float)gScreenHeight,(float)viewport->top,480.0f);viewport->y=MapIntegerMinNew(mapped_y,gScreenHeight-2);
    displayWidth = gScreenWidth;
    scaledWidth = ((float) displayWidth * (float) ((WidgetDispatch*)source)->Slot78()) / 640.0f;
    if (scaledWidth < (0.0f)) {
        roundedWidth = scaledWidth - (0.5f);
    } else {
        roundedWidth = (0.5f) + scaledWidth;
    }
int boundWidth=displayWidth-viewport->x;int resultWidth=(int)roundedWidth;if(resultWidth<boundWidth)boundWidth=resultWidth;viewport->width=boundWidth;
    scaledHeight = ((float) gScreenHeight * (float) (viewport->bottom - viewport->top)) / 480.0f;
    if (scaledHeight < (0.0f)) {
        roundedHeight = scaledHeight - (0.5f);
    } else {
        roundedHeight = (0.5f) + scaledHeight;
    }
    clippedHeight = gScreenHeight - viewport->y;
    height = (int) roundedHeight;
    if (height < clippedHeight) {
        clippedHeight = height;
    }
    viewport->height = clippedHeight;
    renderer = viewport->renderer;
    ((MapRendererDispatchCppNew*)renderer)->Draw( viewport->x, viewport->y, viewport->width, clippedHeight, opacity);
}
int ModelWidget::Slot64(int){return ((AdapterPrefix*)this)->target->Flags();}
int MenuCustomView::Unk20(void){return 0;}
void ModelWidget::Slot10(void){((AdapterPrefix*)this)->target->State();}
void MenuCustomView::Unk24(void){}
void fn_80228DC4(ObservedClipPrefix* context,void* image,int x,int y,int width,int){SetCurrentCanvas(reinterpret_cast<gxCanvas*>(context));ObservedClipRect saved;CopyClipBounds(context,&saved);GetImageWidth(image);int height=GetImageHeight(image);int bottom=y+height;int middle=x+width/2;ClampBoundsToRegion(context,x,y,middle,bottom);SetBoundsFromRect(context,&saved);ClampBoundsToRegion(context,middle,y,x+width,bottom);SetBoundsFromRect(context,&saved);}
void fn_80228E80(ObservedClipPrefix* context,void* image,int x,int y,int height,int){SetCurrentCanvas(reinterpret_cast<gxCanvas*>(context));ObservedClipRect saved;CopyClipBounds(context,&saved);int width=GetImageWidth(image);int imageHeight=GetImageHeight(image);int middle=y+height/2;ClampBoundsToRegion(context,x,y,x+imageHeight,middle);SetBoundsFromRect(context,&saved);ClampBoundsToRegion(context,x,middle,x+width,y+height);SetBoundsFromRect(context,&saved);}
int MakeWidgetToken(int x,int y){return x+1000*y;}
























inline void IButton::Slot3C(int, int) {((CallbackPrefix*)this)->active=1;Slot84();}
inline void IButton::Slot40(int, int) {
 Slot84();active=0;
 if(flag18&&context!=(void*)-66666){if(!callback||callback(context))SetWidgetWindowResult(reinterpret_cast<int>(context));}
}
inline int IButton::Slot88(void) {
u32 result;
 if(context!=(void*)-66666){if(flag18)result=2+(active!=0);else result=0;}else result=1;
 if(child->Frames()==3&&result==3)result=1;return result;
}
inline void IButton::Slot58(void) {Slot84();flag18=1;}
inline void IButton::Slot5C(void) {Slot84();flag18=0;}
inline void IButton::Slot7C(void) {

 if(flag257&&active&&flag18){if(!callback||callback(context))SetWidgetWindowResult(reinterpret_cast<int>(context));}
 UIWidget::Slot7C();
}





inline int gText::Slot88(void) {int* value=((IntWatchPrefix*)this)->value;if(value)return *value;return 0;}


inline void RadioButton::Slot0C(void) {Slot74(0,0);}
inline void RadioButton::Slot58(void) {Slot84();flag18=1;}
inline void RadioButton::Slot5C(void) {Slot84();flag18=0;}
inline void RadioButton::Slot3C(int, int) {LeafStoredValue* fields=(LeafStoredValue*)this;if(fields->destination)*fields->destination=fields->value;}
inline int RadioButton::Slot88(void) {int result=0;if(this->flag18)result=2;int selected=0;int* value=(int*)((WidgetFragment*)this)->label;if(value&&*value==(int)((WidgetFragment*)this)->unknown258)selected=1;return (selected!=0)|result;}
inline void UIImageButton::Slot28(void) {const char* label;int height=this->bottom-this->top;label=((WidgetDispatch*)this)->Slot88();int width=((WidgetDispatch*)this)->Slot78();DelegatePaintPrefix* f=(DelegatePaintPrefix*)(this);f->child->Paint(f->first,f->second,f->third,width,height,label);}
inline void TabButton::Slot34(void) {flag19=1;WidgetMarkDirty(this);((PointerEventDispatch*)this)->Slot3c(left,top);}
inline void TabButton::Slot3C(int, int) {LeafStoredValue* fields=(LeafStoredValue*)this;if(fields->destination)*fields->destination=fields->value;}
inline int TabButton::Slot68(void) {return 1;}
inline int UIImageButton::Slot70(int x, int y) {return child->Hit(posX,posY,x,y);}
inline void UIImageButton::Slot20(int dx, int dy) {UIWidget::Slot20(dx,dy);((WidgetFragment*)this)->y+=dx;((WidgetFragment*)this)->width+=dy;}


inline RichCaption::~RichCaption(void) {DeleteFont(((RichCaptionPrefix*)this)->renderer);}
inline void RichCaption::Slot7C(void) {UIWidget::Slot7C();RichCaptionPrefix* f=(RichCaptionPrefix*)this;const char* label=f->label;if(strcmp(label,f->text)!=0){strcpy(f->text,label);int width=GetFontTextWidth(f->renderer,f->label);int oldWidth=Slot78();if(oldWidth>width)width=oldWidth;int height=GetFontTotalHeight(f->renderer);SetWidgetSize(this,width,height);WidgetMarkDirty(this);}}



inline void UIArrowButton::Slot3C(int,int){active=1;elapsed=(0.0f);if(flag1a)dirty=1;}
inline void UIArrowButton::Slot40(int,int){active=0;if(flag1a)dirty=1;}
inline void UIArrowButton::Slot58(void){flag18=1;elapsed=(0.0f);if(flag1a)dirty=1;}
inline void UIArrowButton::Slot5C(void){flag18=0;if(flag1a)dirty=1;}
inline int UIArrowButton::Slot70(int x,int y){return IsPixelInBounds(handle,x-left,y-top,0);}



inline void ListBox::Slot3C(int x, int y) {
direction=0;active=1;((RowInputDispatch*)this)->Slot4c(x,y);
}
inline void DropdownList::Slot3C(int x, int y) {
 int height=bottom-top;direction=0;active=1;((RowInputDispatch*)this)->Slot4c(x,y-height-3);
}
inline void DropdownList::Slot4C(int x, int y) {ListBox::Slot4C(x,y-(bottom-top)-3);}
inline void ListBox::Slot54(void) {SetListViewport(view,view->start+1);}
inline void ListBox::Slot50(void) {SetListViewport(view,view->start-1);}
inline void ListBox::Slot40(int, int) {active=0;direction=0;}
inline int ListBox::Slot68(void) {return 1;}
inline int Input::Slot68(void) {return 1;}
inline void Input::Slot58(void) {WidgetMarkDirty(this);flag18=1;}
inline void Input::Slot5C(void) {WidgetMarkDirty(this);flag18=0;}
inline void* Input::Slot60(void) {return ((TextEntryPrefix*)this)->first;}
inline void CDetect::Slot58(void) {flag18=1;WidgetMarkDirty(this);}
inline void CDetect::Slot5C(void) {flag18=0;WidgetMarkDirty(this);}
inline const char* CDetect::Slot88(void) {return(char*)this+0x254;}
inline int CDetect::Slot84(void) {int result=0;if(flag18)result=2;return result;}











}

// Allocation/offset guards for observed storage views, not recovered class declarations.
typedef char CustomTextObservedAllocation[sizeof(RotatingChoiceFieldsNew)==0x374?1:-1];
typedef char CustomTextResourceOffset[((unsigned long)&((RotatingChoiceFieldsNew*)0)->resource)==0x368?1:-1];
typedef char CustomTextModeOffset[((unsigned long)&((RotatingChoiceFieldsNew*)0)->mode)==0x36c?1:-1];
typedef char CustomTextContextOffset[((unsigned long)&((RotatingChoiceFieldsNew*)0)->pose)==0x370?1:-1];
typedef char ColumnObservedAllocation[sizeof(PageTextPrefix)==0x264?1:-1];
typedef char ColumnRowHeightOffset[((unsigned long)&((PageTextPrefix*)0)->rowHeight)==0x250?1:-1];
typedef char ColumnListOffset[((unsigned long)&((PageTextPrefix*)0)->list)==0x254?1:-1];
typedef char ResourceTextObservedAllocation[sizeof(ResourceTextPrefix)==0x2a0?1:-1];

// Unit-owned globals (only declared extern above), in address order.
ModuleTag lbl_8055EFB0;
MenuItem lbl_80490920;
u32 lbl_8055EFB8 = ARGB(0x7F, 0, 0, 0);
KeyDetect gKeyDetect;
unsigned char lbl_8055EFBC;
