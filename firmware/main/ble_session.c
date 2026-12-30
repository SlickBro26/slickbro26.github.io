#include "ble_session.h"
void ble_session_reset(ble_session_t *s) { *s=(ble_session_t){0}; }
bool ble_session_connect(ble_session_t *s,uint16_t conn) {
    if(s->connected) return false;
    ble_session_reset(s);s->connected=true;s->conn=conn;return true;
}
bool ble_session_allowed(const ble_session_t *s,uint16_t conn,bool encrypted,bool authenticated,bool paused) {
    return s->connected && s->conn==conn && encrypted && authenticated && !paused;
}
