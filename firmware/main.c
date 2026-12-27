#include <efi.h>
#include <efilib.h>
#define W 960
#define H 540
#define S 250
typedef EFI_GRAPHICS_OUTPUT_BLT_PIXEL Pixel;
extern Pixel _binary_art_bin_start[];
static Pixel frame[W*H];
static EFI_STATUS launch(EFI_HANDLE self,int n){
 EFI_LOADED_IMAGE *me;
 EFI_STATUS rc=BS->HandleProtocol(self,&LoadedImageProtocol,(VOID**)&me);
 if(EFI_ERROR(rc))return rc;
 EFI_DEVICE_PATH *path=FileDevicePath(me->DeviceHandle,n?L"\\EFI\\Microsoft\\Boot\\bootmgfw.efi":L"\\EFI\\ubuntu\\shimx64.efi");
 if(!path)return EFI_OUT_OF_RESOURCES;
 EFI_HANDLE child;
 rc=BS->LoadImage(FALSE,self,path,NULL,0,&child);
 FreePool(path);
 if(EFI_ERROR(rc))return rc;
 return BS->StartImage(child,NULL,NULL);
}
EFI_STATUS efi_main(EFI_HANDLE self, EFI_SYSTEM_TABLE *st){
 InitializeLib(self,st);
 EFI_GRAPHICS_OUTPUT_PROTOCOL *g=NULL;
 int choice=0,t=0,error=0;
 EFI_STATUS rc=BS->HandleProtocol(st->ConsoleOutHandle,&GraphicsOutputProtocol,(VOID**)&g);
 if(EFI_ERROR(rc))rc=BS->LocateProtocol(&GraphicsOutputProtocol,NULL,(VOID**)&g);
 UINTN w=0,h=0,dw=0,dh=0;
 Pixel *scaled=NULL;
 int graphics=0;
 if(!EFI_ERROR(rc)&&g&&g->Mode&&g->Mode->Info){
  w=g->Mode->Info->HorizontalResolution; h=g->Mode->Info->VerticalResolution;
  if(w>=480&&h>=270&&w<=8192&&h<=8192){
   dw=w>2560?2560:w;
   if(dw*H>h*W)dw=h*W/H;
   dh=dw*H/W;
   scaled=AllocatePool(dw*dh*sizeof(Pixel));
   graphics=scaled!=NULL;
  }
 }
 st->ConOut->ClearScreen(st->ConOut);
 Print(L"PrismBoot: T = text menu   Esc = exit\r\n");
 int redraw=1;
 INTN wave[]={0,2,4,6,7,8,8,8,7,6,4,2,0,-2,-4,-6,-7,-8,-8,-8,-7,-6,-4,-2};
 for(;;){
  EFI_INPUT_KEY key;
  if(!EFI_ERROR(st->ConIn->ReadKeyStroke(st->ConIn,&key))){
   if(key.ScanCode==SCAN_ESC){st->ConOut->ClearScreen(st->ConOut);return EFI_SUCCESS;}
   if(key.ScanCode>=1&&key.ScanCode<=4){choice=1-choice;error=0;redraw=1;}
   if(key.UnicodeChar=='t'||key.UnicodeChar=='T'){graphics=0;redraw=1;}
   if(key.UnicodeChar==13){
    if(scaled){FreePool(scaled);scaled=NULL;}
    graphics=0;redraw=1;
    EFI_STATUS rc=launch(self,choice);
    error=EFI_ERROR(rc);
    if(!error)return rc;
   }
  }
  if(!graphics){
   if(redraw){
    st->ConOut->ClearScreen(st->ConOut);
    st->ConOut->SetAttribute(st->ConOut,EFI_WHITE|EFI_BACKGROUND_BLUE);
    st->ConOut->ClearScreen(st->ConOut);
    st->ConOut->OutputString(st->ConOut,L"PRISMBOOT\r\n\r\n");
    st->ConOut->OutputString(st->ConOut,choice?L"   Ubuntu\r\n > Windows\r\n":L" > Ubuntu\r\n   Windows\r\n");
    st->ConOut->OutputString(st->ConOut,L"\r\nArrows: choose    Enter: start    Esc: exit\r\n");
    if(error)st->ConOut->OutputString(st->ConOut,L"Could not start this system. Press Esc for recovery.\r\n");
    redraw=0;
   }
   BS->Stall(40000);continue;
  }
  CopyMem(frame,_binary_art_bin_start,sizeof frame);
  for(int i=0;i<2;i++){
   Pixel *card=_binary_art_bin_start+W*H+(2*i+(choice==i))*S*S;
   int top=152+(choice==i?wave[t]-9:4);
   for(int y=0;y<S;y++)for(int x=0;x<S;x++){
    Pixel p=card[y*S+x];
    if(!p.Reserved)continue;
    int shift=(choice==i)?(y-125)*wave[t]/250:0;
    frame[(top+y)*W+209+292*i+x+shift]=p;
   }
  }
  for(UINTN y=0;y<dh;y++){
   Pixel *src=frame+(y*H/dh)*W;
   for(UINTN x=0;x<dw;x++)scaled[y*dw+x]=src[x*W/dw];
  }
  if(EFI_ERROR(g->Blt(g,scaled,EfiBltBufferToVideo,0,0,(w-dw)/2,(h-dh)/2,dw,dh,0))){
   graphics=0;redraw=1;continue;
  }
  t=(t+1)%24;BS->Stall(67000);
 }
}
