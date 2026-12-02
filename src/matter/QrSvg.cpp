#include "matter/MatterService.h"
extern "C" {
#include <src/libs/qrcode/qrcodegen.h>
}
namespace thermostat {
std::string matterQrSvg(const std::string& payload){
 if(payload.rfind("MT:",0)!=0||payload.size()>128)return {};
 uint8_t temp[qrcodegen_BUFFER_LEN_FOR_VERSION(6)],qr[qrcodegen_BUFFER_LEN_FOR_VERSION(6)];
 if(!qrcodegen_encodeText(payload.c_str(),temp,qr,qrcodegen_Ecc_MEDIUM,1,6,qrcodegen_Mask_AUTO,true))return {};
 int size=qrcodegen_getSize(qr);std::string svg="<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"0 0 "+std::to_string(size+8)+" "+std::to_string(size+8)+"\" shape-rendering=\"crispEdges\"><rect width=\"100%\" height=\"100%\" fill=\"white\"/><path fill=\"black\" d=\"";
 for(int y=0;y<size;y++)for(int x=0;x<size;x++)if(qrcodegen_getModule(qr,x,y))svg+="M"+std::to_string(x+4)+","+std::to_string(y+4)+"h1v1h-1z";
 return svg+="\"/></svg>";
}
}
