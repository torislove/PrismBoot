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
 EFI_GRAPHICS_OUTPUT_PROTOCOL *g;
 if(EFI_ERROR(BS->LocateProtocol(&GraphicsOutputProtocol,NULL,(VOID**)&g)))return EFI_UNSUPPORTED;
 UINTN w=g->Mode->Info->HorizontalResolution,h=g->Mode->Info->VerticalResolution;
 if(w<W||h<H)return EFI_UNSUPPORTED;
 st->ConOut->ClearScreen(st->ConOut);
 int choice=0,t=0,error=0;
 INTN wave[]={0,2,4,6,7,8,8,8,7,6,4,2,0,-2,-4,-6,-7,-8,-8,-8,-7,-6,-4,-2};
 for(;;){
  EFI_INPUT_KEY key;
  if(!EFI_ERROR(st->ConIn->ReadKeyStroke(st->ConIn,&key))){
   if(key.ScanCode==SCAN_ESC){st->ConOut->ClearScreen(st->ConOut);return EFI_SUCCESS;}
   if(key.ScanCode>=1&&key.ScanCode<=4){choice=1-choice;error=0;}
   if(key.UnicodeChar==13){
    EFI_STATUS rc=launch(self,choice);
    error=EFI_ERROR(rc);
    if(!error)return rc;
   }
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
  if(EFI_ERROR(g->Blt(g,frame,EfiBltBufferToVideo,0,0,(w-W)/2,(h-H)/2,W,H,0)))return EFI_DEVICE_ERROR;
  if(error){st->ConOut->SetCursorPosition(st->ConOut,0,0);Print(L"Loader unavailable. Select another system or press Esc.");}
  t=(t+1)%24;BS->Stall(67000);
 }
}
