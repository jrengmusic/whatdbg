/** @file SessionPrettyPrint.cpp
 *  @brief Windows pretty-print formatters for common C++ types via dbgeng.
 *
 *  Platform counterpart to SessionPrettyPrint_mac.cpp (macOS liblldb). Provides
 *  human-readable display strings for jam::String, std::string, std::unique_ptr,
 *  and std::vector. The raw memory layout of each one needs interpretation for DAP display.
 */

#include "PrettyPrint.h"

namespace debug
{
/*____________________________________________________________________________*/

bool shouldSkipSymbol (const jam::String& name) noexcept
{
    return name.startsWith (static_cast<char> (Chars::lessThan))
        or name.startsWith (Id::leakDetector)
        or name.startsWith (Id::virtualTable)
        or name.compare (text::Tokens::juceSentinel) == 0
        or name.compare (text::Tokens::jamSentinel) == 0;
}

bool isTypeNamed (const jam::String& typeName, std::string_view name) noexcept
{
    const int position { typeName.indexOf (name) };
    const int templateStart { typeName.indexOf (static_cast<char> (Chars::lessThan)) };

    return position >= 0 and (templateStart < 0 or position < templateStart);
}

#if JAM_WINDOWS

static std::uint64_t parseHexAddress (std::string_view valueText) noexcept
{
    const jam::String cleaned { jam::String { valueText }.replace (text::Tokens::digitSeparator, {}).trim() };
    std::uint64_t address { 0 };

    if (cleaned.startsWith (Id::hexPrefix))
    {
        const std::string_view digits { std::string_view { cleaned }.substr (Id::hexPrefix.toString().size()) };
        const auto [end, error] { std::from_chars (digits.data(), digits.data() + digits.size(), address, jam::Codec::Hex::radix) };
        jam::ignoreUnused (end, error);
    }

    return address;
}

static jam::String stripDecimalPrefix (std::string_view input) noexcept
{
    static constexpr std::string_view prefix { text::Tokens::decimalPrefix };
    jam::String result;

    for (size_t position { 0 }; position < input.size(); ++position)
    {
        const std::string_view remaining { input.substr (position) };
        const bool isNumberStart { position == 0 or std::isalnum (static_cast<unsigned char> (input.at (position - 1))) == 0 };
        const bool hasDigit { remaining.size() > prefix.size() and jam::Codec::Ascii::isDigit (remaining.at (prefix.size())) };

        if (isNumberStart and hasDigit and remaining.substr (0, prefix.size()).compare (prefix) == 0)
            position += prefix.size();

        result.pushBack (input.at (position));
    }

    return result;
}

jam::String formatSymbolValue (std::string_view rawValue) noexcept
{
    const size_t quoteStart { jam::Utilities::findMinimum (rawValue.find (static_cast<char> (Chars::doubleQuote)), rawValue.find (static_cast<char> (Chars::singleQuote))) };
    const size_t numberSize { jam::Utilities::findMinimum (quoteStart, rawValue.size()) };
    jam::String result { stripDecimalPrefix (jam::String { rawValue.substr (0, numberSize) }.replace (text::Tokens::digitSeparator, {})) };
    result.append (rawValue.substr (numberSize));

    if (result.startsWith (Id::hexPrefix))
    {
        const int spacePos { result.indexOf (static_cast<char> (Chars::space)) };

        if (spacePos > 0)
        {
            result = result.substring (0, static_cast<size_t> (spacePos));
        }
    }

    if (result.startsWith (text::Tokens::classPrefix) or result.startsWith (text::Tokens::structPrefix))
    {
        result.clear();
    }

    return result;
}

static jam::String readTargetString (IDebugDataSpaces4* dataSpaces, ULONG64 address, int size) noexcept
{
    static constexpr int maxStringReadSize { 256 };

    std::array<char, maxStringReadSize> buffer {};
    ULONG numBytes { 0 };
    const HRESULT hr { dataSpaces->ReadVirtual (address, buffer.data(), static_cast<ULONG> (jam::Utilities::findMinimum (size, maxStringReadSize)), &numBytes) };

    if (SUCCEEDED (hr))
        return jam::String { jam::Codec::Utf8::getPrefix (std::string_view { buffer.data(), static_cast<size_t> (numBytes) }) };

    return {};
}

static int findChildByName (IDebugSymbolGroup2* group, ULONG parentIndex,
                            ULONG totalCount, std::string_view childName) noexcept
{
    for (ULONG i { parentIndex + 1 }; i < totalCount; ++i)
    {
        DEBUG_SYMBOL_PARAMETERS childParams {};
        const HRESULT hr { group->GetSymbolParameters (i, 1, &childParams) };

        if (SUCCEEDED (hr) and childParams.ParentSymbol == parentIndex)
        {
            static constexpr int childNameSize { 256 };
            std::array<char, childNameSize> nameBuffer {};
            group->GetSymbolName (i, nameBuffer.data(), childNameSize, nullptr);

            if (childName.compare (nameBuffer.data()) == 0)
                return static_cast<int> (i);
        }
    }

    return -1;
}

static jam::String getChildValueText (IDebugSymbolGroup2* group, int index) noexcept
{
    jam::String result;

    if (index >= 0)
    {
        static constexpr int valueSize { 512 };
        std::array<char, valueSize> buffer {};
        const HRESULT hr { group->GetSymbolValueText (
            static_cast<ULONG> (index), buffer.data(), valueSize, nullptr) };

        if (SUCCEEDED (hr))
        {
            result = jam::String { buffer.data() };
        }
    }

    return result;
}

static int findExpandedChild (IDebugSymbolGroup2* group, ULONG parentIndex, std::string_view childName) noexcept
{
    group->ExpandSymbol (parentIndex, TRUE);
    ULONG count { 0 };
    group->GetNumberSymbols (&count);

    return findChildByName (group, parentIndex, count, childName);
}

static int findMyval2 (IDebugSymbolGroup2* group, ULONG symbolIndex) noexcept
{
    const int mypairIdx { findExpandedChild (group, symbolIndex, Id::msvcPair) };

    return mypairIdx >= 0 ? findExpandedChild (group, static_cast<ULONG> (mypairIdx), Id::msvcValue) : -1;
}

static int getChildNumber (IDebugSymbolGroup2* group, int parentIndex, std::string_view childName) noexcept
{
    const jam::String valueText { getChildValueText (group, findExpandedChild (group, static_cast<ULONG> (parentIndex), childName)) };

    return valueText.startsWith (Id::hexPrefix) ? static_cast<int> (parseHexAddress (valueText))
                                                : valueText.replace (text::Tokens::decimalPrefix, {}).getIntValue();
}

static jam::String getStdStringText (IDebugSymbolGroup2* group, IDebugDataSpaces4* dataSpaces,
                                     int bxIdx, int stringSize, int capacity) noexcept
{
    jam::String result;
    static constexpr int ssoBufferSize { 16 };
    static constexpr char quote { static_cast<char> (Chars::doubleQuote) };

    if (capacity < ssoBufferSize)
    {
        const int bufIdx { findExpandedChild (group, static_cast<ULONG> (bxIdx), Id::msvcBuffer) };
        const jam::String bufValue { getChildValueText (group, bufIdx) };
        const int quoteStart { bufValue.indexOf (quote) };
        const int quoteEnd { bufValue.lastIndexOf (quote) };

        if (quoteStart >= 0 and quoteEnd > quoteStart)
            result = bufValue.substring (static_cast<size_t> (quoteStart), static_cast<size_t> (quoteEnd + 1));
    }
    else if (stringSize == 0)
    {
        result.pushBack (quote);
        result.pushBack (quote);
    }
    else
    {
        const int ptrIdx { findExpandedChild (group, static_cast<ULONG> (bxIdx), Id::msvcPointer) };
        const std::uint64_t address { parseHexAddress (getChildValueText (group, ptrIdx)) };
        const jam::String targetText { readTargetString (dataSpaces, address, stringSize) };

        if (targetText.isNotEmpty())
        {
            result.pushBack (quote);
            result.append (targetText);
            result.pushBack (quote);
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
        const int stringSize { getChildNumber (group, myval2Idx, Id::msvcSize) };
        const int capacity { getChildNumber (group, myval2Idx, Id::msvcCapacity) };
        const int bxIdx { findExpandedChild (group, static_cast<ULONG> (myval2Idx), Id::msvcStorage) };

        if (bxIdx >= 0)
            result = getStdStringText (group, dataSpaces, bxIdx, stringSize, capacity);
    }

    return result;
}

static jam::String prettyPrintJamString (IDebugSymbolGroup2* group,
                                         IDebugDataSpaces4* dataSpaces,
                                         int symbolIndex) noexcept
{
    const int storageIdx { findExpandedChild (group, static_cast<ULONG> (symbolIndex), Id::storage) };

    return storageIdx >= 0 ? prettyPrintStdString (group, dataSpaces, storageIdx) : jam::String {};
}

static jam::String prettyPrintUniquePtr (IDebugSymbolGroup2* group, int symbolIndex) noexcept
{
    jam::String result;

    const int myval2Idx { findMyval2 (group, static_cast<ULONG> (symbolIndex)) };

    if (myval2Idx >= 0)
    {
        const jam::String ptrValue { getChildValueText (group, myval2Idx) };

        if (ptrValue.startsWith (Id::hexPrefix))
        {
            const std::uint64_t address { parseHexAddress (ptrValue) };
            result = address == 0 ? Id::null.toString() : jam::Codec::Hex::getPrefixed (address);
        }
    }

    return result;
}

static jam::String getVectorSize (IDebugSymbolGroup2* group, IDebugSymbols3* symbols,
                                  int firstIdx, std::uint64_t firstAddr, std::uint64_t lastAddr) noexcept
{
    jam::String result;

    static constexpr int elemTypeSize { 256 };
    std::array<char, elemTypeSize> elemTypeBuffer {};
    group->GetSymbolTypeName (static_cast<ULONG> (firstIdx), elemTypeBuffer.data(), elemTypeSize, nullptr);

    jam::String elemType { elemTypeBuffer.data() };

    if (elemType.endsWith (text::Tokens::pointerSuffix))
    {
        elemType = elemType.dropLastBytes (text::Tokens::pointerSuffix.size());
    }

    ULONG64 moduleBase { 0 };
    ULONG typeId { 0 };
    ULONG elemSize { 0 };

    if (SUCCEEDED (symbols->GetSymbolTypeId (elemType.c_str(), &typeId, &moduleBase))
        and SUCCEEDED (symbols->GetTypeSize (moduleBase, typeId, &elemSize))
        and elemSize > 0)
    {
        const std::uint64_t byteCount { lastAddr - firstAddr };
        result = jam::String { text::Tokens::numElementsPrefix };
        jam::String::appendDecimal (result, static_cast<int64_t> (byteCount / elemSize));
    }

    if (result.isEmpty() and lastAddr > firstAddr)
    {
        const std::uint64_t byteCount { lastAddr - firstAddr };
        result = jam::String { text::Tokens::numElementsPrefix };
        jam::String::appendDecimal (result, static_cast<int64_t> (byteCount));
        result.append (text::Tokens::numBytesSuffix);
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
        const int firstIdx { findExpandedChild (group, static_cast<ULONG> (myval2Idx), Id::msvcFirst) };
        const int lastIdx  { findExpandedChild (group, static_cast<ULONG> (myval2Idx), Id::msvcLast) };

        if (firstIdx >= 0 and lastIdx >= 0)
        {
            const jam::String firstValue { getChildValueText (group, firstIdx) };
            const jam::String lastValue  { getChildValueText (group, lastIdx) };

            if (firstValue.startsWith (Id::hexPrefix) and lastValue.startsWith (Id::hexPrefix))
            {
                const std::uint64_t firstAddr { parseHexAddress (firstValue) };
                const std::uint64_t lastAddr  { parseHexAddress (lastValue) };

                if (firstAddr == 0 and lastAddr == 0)
                {
                    result = jam::String { text::Tokens::numElementsPrefix };
                    jam::String::appendDecimal (result, 0);
                }
                else if (lastAddr >= firstAddr)
                {
                    result = getVectorSize (group, symbols, firstIdx, firstAddr, lastAddr);
                }
            }
        }
    }

    return result;
}

jam::String prettyPrint (IDebugSymbolGroup2* group, IDebugDataSpaces4* dataSpaces,
                         IDebugSymbols3* symbols, int symbolIndex,
                         const jam::String& typeName) noexcept
{
    using Formatter = jam::FixedSizeFunction<jam::Function::pointerCapacity * 4, jam::String()>;

    const std::array<std::pair<std::string_view, Formatter>, 4> formatters { {
        { text::Tokens::jamStringType,     [group, dataSpaces, symbolIndex] { return prettyPrintJamString (group, dataSpaces, symbolIndex); } },
        { text::Tokens::stringType,        [group, dataSpaces, symbolIndex] { return prettyPrintStdString (group, dataSpaces, symbolIndex); } },
        { text::Tokens::uniquePointerType, [group, symbolIndex] { return prettyPrintUniquePtr (group, symbolIndex); } },
        { text::Tokens::vectorType,        [group, symbols, symbolIndex] { return prettyPrintVector (group, symbols, symbolIndex); } }
    } };

    for (const auto& [name, formatter] : formatters)
        if (isTypeNamed (typeName, name)) return formatter();

    return {};
}

#endif // JAM_WINDOWS

/**______________________________END OF NAMESPACE______________________________*/
} // namespace debug
