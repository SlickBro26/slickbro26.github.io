#include "ota_credentials.h"
#include <string.h>
#include "nvs.h"
#include "esp_random.h"
#include "freertos/FreeRTOS.h"
#include "freertos/portmacro.h"

static portMUX_TYPE mux=portMUX_INITIALIZER_UNLOCKED;
static char password[OTA_PASSWORD_MAX+1];
static bool dirty;
bool ota_password_valid(const uint8_t *p,size_t n) {
    if(!p || n<OTA_PASSWORD_MIN || n>OTA_PASSWORD_MAX) return false;
    for(size_t i=0;i<n;i++) if(p[i]<33 || p[i]>126) return false;
    return true;
}
bool ota_password_set(const uint8_t *p,size_t n) {
    if(!ota_password_valid(p,n)) return false;
    portENTER_CRITICAL(&mux);
    memset(password,0,sizeof(password));memcpy(password,p,n);dirty=true;
    portEXIT_CRITICAL(&mux);
    return true;
}
bool ota_password_get(char out[OTA_PASSWORD_MAX+1]) {
    portENTER_CRITICAL(&mux);memcpy(out,password,sizeof(password));portEXIT_CRITICAL(&mux);
    return out[0]!=0;
}
void ota_credentials_init(void) {
    char stored[OTA_PASSWORD_MAX+1]={0};
    nvs_handle_t h;
    /* Refuse to replace credentials after an unexpected storage failure. */
    if(nvs_open("dash_ota",NVS_READWRITE,&h)!=ESP_OK) return;
    size_t n=sizeof(stored);
    esp_err_t err=nvs_get_blob(h,"password_v1",stored,&n);
    nvs_close(h);
    if(err==ESP_OK){
        if(n>=OTA_PASSWORD_MIN+1 && n<=sizeof(stored) && stored[n-1]==0 &&
           ota_password_valid((const uint8_t*)stored,n-1)){
            portENTER_CRITICAL(&mux);memcpy(password,stored,n);dirty=false;portEXIT_CRITICAL(&mux);
        }
        return;
    }
    if(err!=ESP_ERR_NVS_NOT_FOUND) return;
    uint8_t random[12];
    static const char hex[]="0123456789abcdef";
    esp_fill_random(random,sizeof(random));
    for(unsigned i=0;i<sizeof(random);i++){stored[i*2]=hex[random[i]>>4];stored[i*2+1]=hex[random[i]&15];}
    ota_password_set((const uint8_t*)stored,sizeof(random)*2);
}
bool ota_credentials_save_pending(void) {
    char snapshot[sizeof(password)];
    portENTER_CRITICAL(&mux);
    bool pending=dirty;
    if(pending){memcpy(snapshot,password,sizeof(snapshot));dirty=false;}
    portEXIT_CRITICAL(&mux);
    if(!pending) return true;
    nvs_handle_t h;
    bool ok=false;
    if(nvs_open("dash_ota",NVS_READWRITE,&h)==ESP_OK){
        ok=nvs_set_blob(h,"password_v1",snapshot,strlen(snapshot)+1)==ESP_OK && nvs_commit(h)==ESP_OK;
        nvs_close(h);
    }
    if(!ok){portENTER_CRITICAL(&mux);dirty=true;portEXIT_CRITICAL(&mux);}
    return ok;
}
