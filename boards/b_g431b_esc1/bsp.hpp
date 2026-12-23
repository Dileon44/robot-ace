#ifndef __BOARD_BSP_HPP
#define __BOARD_BSP_HPP

#include "bsp_cfg.h"
#include "def_types.h"

namespace boards::b_g431b_esc1 {

RET_STATE_t InitModules();
RET_STATE_t DeInitModules();

}  // namespace boards::b_g431b_esc1

#endif /* __BOARD_BSP_HPP */
