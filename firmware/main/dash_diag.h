#pragma once
#include "dash_diag_record.h"
#include "esp_err.h"
void dash_diag_init(void);
void dash_diag_checkpoint(uint32_t stage,esp_err_t error);
void dash_diag_finish(void);
typedef esp_err_t (*dash_diag_emit_t)(void *ctx,const char *line);
esp_err_t dash_diag_report(dash_diag_emit_t emit,void *ctx);
