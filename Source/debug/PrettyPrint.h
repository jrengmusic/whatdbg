#pragma once
#include <jam.h>
#include "../generated/Generated.h"

#if JAM_WINDOWS
#include <dbgeng.h>
#endif // JAM_WINDOWS

#if JAM_MAC
#include <lldb/API/LLDB.h>
#endif // JAM_MAC

namespace debug
{
/*____________________________________________________________________________*/

/** Return true if a symbol/variable name should be hidden from the DAP variable panel.
 *
 *  Hides the names that start with "<", "__vfptr", or "leakDetector", and the link check
 *  objects of the JUCE and JAM modules. These are compiler-injected or framework-injected
 *  symbols with no user-visible meaning.
 *
 *  @param name  Symbol or variable name as reported by the debug engine.
 *  @return true if the symbol should be skipped.
 */
bool shouldSkipSymbol (const jam::String& name) noexcept;

/** Tells whether a type is the named type or one of its template instances.
 *
 *  A name that occurs only inside the template arguments does not match, so a
 *  std::vector of jam::String is not a jam::String.
 *
 *  @param typeName  Type name as reported by the debug engine.
 *  @param name      Name, or start of the name, of the type to find.
 *  @return true when the name occurs before the first template argument list.
 */
bool isTypeNamed (const jam::String& typeName, std::string_view name) noexcept;

#if JAM_WINDOWS

/** Format a raw symbol value string for display in the DAP variable panel.
 *
 *  Applies a sequence of transformations to produce a clean, readable value:
 *  - Removes the backticks that dbgeng puts between the digits of an address.
 *  - Removes the "0n" decimal prefixes.
 *  - Leaves the text from the first quote unchanged, because it is a string or a character of the target.
 *  - When the value starts with "0x", drops everything after the first space.
 *  - Suppresses composite-type echoes where dbgeng repeats the type name as
 *    the value (e.g. "class Foo", "struct Bar") — replaced with an empty string
 *    so the type column carries the type information instead.
 *
 *  @param rawValue  Raw value text as returned by IDebugSymbolGroup2::GetSymbolValueText.
 *  @return Cleaned value string suitable for the DAP "value" field.
 */
jam::String formatSymbolValue (std::string_view rawValue) noexcept;

/** Attempt to pretty-print a symbol using its known type name.
 *
 *  Dispatches on the type name to one formatter: jam::String, std::basic_string of char,
 *  std::unique_ptr, or std::vector. Expands the symbol group as needed (via
 *  IDebugSymbolGroup2::ExpandSymbol) to access struct internals.
 *  All ExpandSymbol calls modify the provided group object persistently.
 *
 *  @param group        Symbol group containing the symbol to pretty-print.
 *  @param dataSpaces   dbgeng data spaces interface for reading target memory.
 *  @param symbols      dbgeng symbols interface for type lookups.
 *  @param symbolIndex  Zero-based index of the symbol in the group.
 *  @param typeName     Type name string from dbgeng (e.g. "std::basic_string\<char,...\>").
 *  @return Formatted display string, or empty if the type is not recognized.
 *
 *  @note Returns empty for unrecognized types — caller should fall back to
 *        formatSymbolValue on the raw value text.
 */
jam::String prettyPrint (IDebugSymbolGroup2* group, IDebugDataSpaces4* dataSpaces,
                         IDebugSymbols3* symbols, int symbolIndex,
                         const jam::String& typeName) noexcept;
#endif // JAM_WINDOWS

#if JAM_MAC

/** Attempt to pretty-print an SBValue using its known type name.
 *
 *  Formats jam::String. Returns empty for every other type. Callers then fall back to
 *  SBValue::GetValue or SBValue::GetSummary, where liblldb formats the types of the
 *  standard library.
 *
 *  @param value     The SBValue to format.
 *  @param typeName  Type name string from LLDB (e.g. "jam::String").
 *  @return Formatted display string, or empty if the type is not recognized.
 */
jam::String prettyPrint (lldb::SBValue& value, const jam::String& typeName) noexcept;
#endif // JAM_MAC

/**______________________________END OF NAMESPACE______________________________*/
} // namespace debug
