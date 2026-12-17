/** @file SessionPrettyPrint_mac.cpp
 *  @brief macOS pretty-print formatter for jam::String via liblldb SB API.
 *
 *  Platform counterpart to SessionPrettyPrint.cpp (Windows dbgeng). liblldb has its own
 *  formatters for the types of the standard library, and none for jam::String.
 */

#include "PrettyPrint.h"

#if JAM_MAC

namespace debug
{
/*____________________________________________________________________________*/

static jam::String prettyPrintJamString (lldb::SBValue& value) noexcept
{
    auto storageChild { value.GetChildMemberWithName (Id::storage.toString().c_str()) };
    const char* summary { storageChild.GetSummary() };

    return summary != nullptr ? jam::String { summary } : jam::String {};
}

jam::String prettyPrint (lldb::SBValue& value, const jam::String& typeName) noexcept
{
    return isTypeNamed (typeName, text::Tokens::jamStringType) ? prettyPrintJamString (value) : jam::String {};
}

/**______________________________END OF NAMESPACE______________________________*/
} // namespace debug

#endif // JAM_MAC
