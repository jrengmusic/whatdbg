/** @file SessionPrettyPrint.cpp
 *  @brief Windows pretty-print formatters for common C++ types via dbgeng.
 *
 *  Platform counterpart to SessionPrettyPrint_mac.cpp (macOS liblldb). Provides
 *  human-readable display strings for juce::String, std::unique_ptr, std::string,
 *  and other types whose raw memory layout needs interpretation for DAP display.
 */

#include <JuceHeader.h>
#include <cstring>
#include "Session.h"
#include "PrettyPrint.h"

#if JUCE_WINDOWS
#include <dbghelp.h>

namespace debug
{

static constexpr const char* dbgengDecimalPrefix { "0n" };

jam::String stripDecimalPrefix (std::string_view input) noexcept
{
    jam::String result { input };
    int searchPos { 0 };

    while (searchPos < static_cast<int> (result.size ()) - 2)
    {
        const int found { result.indexOf (dbgengDecimalPrefix, searchPos) };

        if (found < 0)
        {
            searchPos = static_cast<int> (result.size ());
        }
        else
        {
            const int charAfter { found + 2 };

            if (charAfter < static_cast<int> (result.size ()) and std::isdigit (static_cast<unsigned char> (result.at (static_cast<size_t> (charAfter)))))
            {
                result = result.substring (0, static_cast<size_t> (found)) + result.substring (static_cast<size_t> (charAfter));
            }
            else
            {
                searchPos = found + 2;
            }
        }
    }

    return result;
}

jam::String formatSymbolValue (std::string_view rawValue) noexcept
{
    jam::String result { rawValue };

    result = result.replace ("`", "");
    result = stripDecimalPrefix (result);

    if (result.startsWith ("0x"))
    {
        const int spacePos { result.indexOf (" ") };

        if (spacePos > 0)
        {
            result = result.substring (0, static_cast<size_t> (spacePos));
        }
    }

    if (result.startsWith ("class ") or result.startsWith ("struct "))
    {
        result = "";
    }

    return result;
}

jam::String readTargetString (IDebugDataSpaces4* dataSpaces, ULONG64 address) noexcept
{
    jam::String result;

    if (dataSpaces != nullptr and address != 0)
    {
        static constexpr ULONG maxStringReadSize { 256 };
        char buffer[maxStringReadSize] {};
        ULONG bytesRead { 0 };

        const HRESULT hr { dataSpaces->ReadMultiByteStringVirtual (
            address, maxStringReadSize, buffer, maxStringReadSize, &bytesRead) };

        if (SUCCEEDED (hr) and bytesRead > 0)
        {
            result = jam::String (buffer);
        }
    }

    return result;
}

int findChildByName (IDebugSymbolGroup2* group, ULONG parentIndex,
                     ULONG totalCount, const char* childName) noexcept
{
    for (ULONG i { parentIndex + 1 }; i < totalCount; ++i)
    {
        DEBUG_SYMBOL_PARAMETERS childParams {};
        const HRESULT hr { group->GetSymbolParameters (i, 1, &childParams) };

        if (SUCCEEDED (hr) and childParams.ParentSymbol == parentIndex)
        {
            static constexpr int childNameSize { 256 };
            char nameBuffer[childNameSize] {};
            group->GetSymbolName (i, nameBuffer, childNameSize, nullptr);

            if (std::strcmp (nameBuffer, childName) == 0)
                return static_cast<int> (i);
        }
    }

    return -1;
}

jam::String getChildValueText (IDebugSymbolGroup2* group, int index) noexcept
{
    jam::String result;

    if (index >= 0)
    {
        static constexpr int valueSize { 512 };
        char buffer[valueSize] {};
        const HRESULT hr { group->GetSymbolValueText (
            static_cast<ULONG> (index), buffer, valueSize, nullptr) };

        if (SUCCEEDED (hr))
        {
            result = jam::String (buffer);
        }
    }

    return result;
}

static int findExpandedChild (IDebugSymbolGroup2* group, ULONG parentIndex, const char* childName) noexcept
{
    group->ExpandSymbol (parentIndex, TRUE);
    ULONG count { 0 };
    group->GetNumberSymbols (&count);

    return findChildByName (group, parentIndex, count, childName);
}

static int findMyval2 (IDebugSymbolGroup2* group, ULONG symbolIndex) noexcept
{
    const int mypairIdx { findExpandedChild (group, symbolIndex, "_Mypair") };

    return mypairIdx >= 0 ? findExpandedChild (group, static_cast<ULONG> (mypairIdx), "_Myval2") : -1;
}

static jam::String prettyPrintJuceString (IDebugSymbolGroup2* group,
                                          IDebugDataSpaces4* dataSpaces,
                                          int symbolIndex) noexcept
{
    jam::String result;

    const int textIdx { findExpandedChild (group, static_cast<ULONG> (symbolIndex), "text") };

    if (textIdx >= 0)
    {
        const int dataIdx { findExpandedChild (group, static_cast<ULONG> (textIdx), "data") };

        if (dataIdx >= 0)
        {
            const jam::String dataValue { getChildValueText (group, dataIdx) };
            const std::uint64_t address { parseHexAddress (dataValue) };

            if (address != 0)
            {
                const jam::String content { readTargetString (dataSpaces, address) };
                result = "\"" + content + "\"";
            }
        }
    }

    return result;
}

static jam::String getStdStringText (IDebugSymbolGroup2* group, IDebugDataSpaces4* dataSpaces,
                                     int bxIdx, int stringSize) noexcept
{
    jam::String result;
    static constexpr int ssoThreshold { 16 };

    if (stringSize < ssoThreshold)
    {
        const int bufIdx { findExpandedChild (group, static_cast<ULONG> (bxIdx), "_Buf") };
        const jam::String bufValue { getChildValueText (group, bufIdx) };
        const int quoteStart { bufValue.indexOf ("\"") };
        const int quoteEnd { bufValue.lastIndexOf ("\"") };

        if (quoteStart >= 0 and quoteEnd > quoteStart)
            result = bufValue.substring (static_cast<size_t> (quoteStart), static_cast<size_t> (quoteEnd + 1));
    }
    else
    {
        const int ptrIdx { findExpandedChild (group, static_cast<ULONG> (bxIdx), "_Ptr") };
        const jam::String ptrValue { getChildValueText (group, ptrIdx) };
        const std::uint64_t address { parseHexAddress (ptrValue) };

        if (address != 0)
        {
            const jam::String content { readTargetString (dataSpaces, address) };
            result = "\"" + content + "\"";
        }
    }

    return result;
}

static jam::String prettyPrintStdString (IDebugSymbolGroup2* group,
                                         IDebugDataSpaces4* dataSpaces,
                                         int symbolIndex) noexcept
{
    jam::String result;

    const int myval2Idx { findMyval2 (group, static_cast<ULONG> (symbolIndex)) };

    if (myval2Idx >= 0)
    {
        const int sizeIdx { findExpandedChild (group, static_cast<ULONG> (myval2Idx), "_Mysize") };
        const jam::String sizeText { getChildValueText (group, sizeIdx) };
        const int stringSize { sizeText.replace (dbgengDecimalPrefix, "").getIntValue () };

        const int bxIdx { findExpandedChild (group, static_cast<ULONG> (myval2Idx), "_Bx") };

        if (bxIdx >= 0)
            result = getStdStringText (group, dataSpaces, bxIdx, stringSize);
    }

    return result;
}

static jam::String prettyPrintUniquePtr (IDebugSymbolGroup2* group, int symbolIndex) noexcept
{
    jam::String result;

    const int myval2Idx { findMyval2 (group, static_cast<ULONG> (symbolIndex)) };

    if (myval2Idx >= 0)
    {
        const jam::String ptrValue { getChildValueText (group, myval2Idx) };
        const std::uint64_t address { parseHexAddress (ptrValue) };

        if (address == 0)
        {
            result = "null";
        }
        else
        {
            result = "0x";
            jam::Codec::Hex::appendEncoded (result, address);
        }
    }

    return result;
}

static jam::String getVectorSize (IDebugSymbolGroup2* group, IDebugSymbols3* symbols,
                                  int firstIdx, std::uint64_t firstAddr, std::uint64_t lastAddr) noexcept
{
    jam::String result;

    static constexpr int elemTypeSize { 256 };
    char elemTypeBuffer[elemTypeSize] {};
    group->GetSymbolTypeName (static_cast<ULONG> (firstIdx), elemTypeBuffer, elemTypeSize, nullptr);

    jam::String elemType { elemTypeBuffer };

    if (elemType.endsWith (" *"))
    {
        elemType = elemType.dropLastBytes (2);
    }

    ULONG64 moduleBase { 0 };
    ULONG typeId { 0 };

    if (symbols != nullptr)
    {
        const HRESULT typeResult { symbols->GetSymbolTypeId (
            elemType.c_str (), &typeId, &moduleBase) };

        if (SUCCEEDED (typeResult))
        {
            ULONG elemSize { 0 };
            const HRESULT sizeResult { symbols->GetTypeSize (
                moduleBase, typeId, &elemSize) };

            if (SUCCEEDED (sizeResult) and elemSize > 0)
            {
                const std::uint64_t byteCount { lastAddr - firstAddr };
                result = "size=" + jam::String (static_cast<juce::int64> (byteCount / elemSize));
            }
        }
    }

    if (result.isEmpty () and lastAddr > firstAddr)
    {
        const std::uint64_t byteCount { lastAddr - firstAddr };
        result = "size=" + jam::String (static_cast<juce::int64> (byteCount)) + " bytes";
    }

    return result;
}

static jam::String prettyPrintVector (IDebugSymbolGroup2* group,
                                      IDebugSymbols3* symbols,
                                      int symbolIndex) noexcept
{
    jam::String result;

    const int myval2Idx { findMyval2 (group, static_cast<ULONG> (symbolIndex)) };

    if (myval2Idx >= 0)
    {
        const int firstIdx { findExpandedChild (group, static_cast<ULONG> (myval2Idx), "_Myfirst") };
        const int lastIdx  { findExpandedChild (group, static_cast<ULONG> (myval2Idx), "_Mylast") };

        if (firstIdx >= 0 and lastIdx >= 0)
        {
            const jam::String firstValue { getChildValueText (group, firstIdx) };
            const jam::String lastValue  { getChildValueText (group, lastIdx) };

            const std::uint64_t firstAddr { parseHexAddress (firstValue) };
            const std::uint64_t lastAddr  { parseHexAddress (lastValue) };

            if (firstAddr == 0 and lastAddr == 0)
            {
                result = "size=0";
            }
            else if (lastAddr >= firstAddr)
            {
                result = getVectorSize (group, symbols, firstIdx, firstAddr, lastAddr);
            }
        }
    }

    return result;
}

jam::String prettyPrint (IDebugSymbolGroup2* group, IDebugDataSpaces4* dataSpaces,
                         IDebugSymbols3* symbols, int symbolIndex,
                         const jam::String& typeName) noexcept
{
    jam::String result;

    if (group != nullptr and dataSpaces != nullptr)
    {
        const std::vector<std::pair<std::string_view, std::function<jam::String ()>>> formatters
        {
            { "juce::String",           [&] { return prettyPrintJuceString (group, dataSpaces, symbolIndex); } },
            { "std::basic_string<char", [&] { return prettyPrintStdString (group, dataSpaces, symbolIndex); } },
            { "std::unique_ptr<",       [&] { return prettyPrintUniquePtr (group, symbolIndex); } },
            { "std::vector<",           [&] { return prettyPrintVector (group, symbols, symbolIndex); } }
        };

        const auto matchedFormatter { std::find_if (formatters.begin (), formatters.end (),
            [&typeName] (const auto& entry)
            {
                const auto& [typeSubstring, formatter] { entry };
                return typeName.contains (typeSubstring);
            }) };

        if (matchedFormatter != formatters.end ())
        {
            const auto& [typeSubstring, formatter] { *matchedFormatter };
            result = formatter ();
        }
    }

    return result;
}

} // namespace debug

#endif // JUCE_WINDOWS
