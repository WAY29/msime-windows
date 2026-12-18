#pragma once

#include <cstdint>

namespace FanyImeIpc
{
constexpr bool CanSendFocusSessionReady(uint64_t client_id, uint64_t activation_epoch, uint64_t focus_token)
{
    return client_id != 0 && activation_epoch != 0 && focus_token != 0;
}

// Check only a handoff between clients. Win+. can leave a route behind after its
// window has gone away, so unknown foreground ownership must still allow recovery.
template <typename OwnsInput> bool CanResumeClient(uint64_t active, uint64_t incoming, OwnsInput owns_input)
{
    return !active || active == incoming || owns_input(incoming) || !owns_input(active);
}
} // namespace FanyImeIpc
