#include "app_config.h"
#if TRANS_MULTI_BLE_EN != 1 || TRANS_MULTI_BLE_MASTER_NUMS != 1 || TRANS_MULTI_BLE_SLAVE_NUMS != 0
#error "Wireless Grid requires one vendor central link and no peripheral links"
#endif
#if TCFG_USER_BLE_ENABLE != 1 || TCFG_USER_BT_CLASSIC_ENABLE != 0
#error "Expected BLE-only SDK configuration"
#endif
int main(void){return 0;}
