#include "codclassic_pch.h"

#include <rex/hook.h>

extern "C" REX_FUNC(__imp__sub_820EBD88);  // Sys_QueEvent

REX_HOOK_RAW(sub_820EBD88) {
  // The two halves of each stick axis share one event value. On a direct
  // reversal, the second half can queue its release after the first half
  // already queued the new direction. CL_JoystickEvent keeps the last value.
  // At these release sites r31 points to the flags updated by this poll.
  const uint32_t caller = static_cast<uint32_t>(ctx.lr);
  if ((caller == 0x820EAEF0 && REX_LOAD_U32(ctx.r31.u32 + 92)) ||  // X negative is active
      (caller == 0x820EB06C && REX_LOAD_U32(ctx.r31.u32 + 80))) {  // Y positive is active
    return;
  }
  __imp__sub_820EBD88(ctx, base);
}
