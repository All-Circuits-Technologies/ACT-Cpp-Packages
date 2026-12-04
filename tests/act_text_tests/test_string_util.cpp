// SPDX-FileCopyrightText: 2026 Benoit Rolandeau <benoit.rolandeau@allcircuits.com>
//
// SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1

/**
 * @file test_string_util.cpp
 * @brief Unit tests of StringUtil.
 *
 * Covers trimming (in place and copying, whitespace or given characters, multi-byte characters
 * kept, usable by the standard algorithms), case conversion and case insensitive comparison, the
 * iterable to string and the double to string conversions, the hexadecimal conversions and checks,
 * the IPv4 address validation, the UTF-8 and ASCII validations, the UTF-8 byte order mark removal,
 * the escaping of the control characters, and the extraction of the last line of a text.
 */

#include "act_text/string_util.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdlib>
#include <limits>
#include <list>
#include <locale>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

namespace act::text::StringUtil
{
namespace
{

    TEST(StringUtilTest, TrimRemovesLeadingAndTrailingWhitespace)
    {
        std::string value = " \t\n value with inner spaces \r\n";

        std::string &result = Trim(value);

        EXPECT_EQ(value, "value with inner spaces");
        EXPECT_EQ(&result, &value);
    }

    TEST(StringUtilTest, LtrimRemovesOnlyLeadingWhitespace)
    {
        std::string value = "  value  ";

        Ltrim(value);

        EXPECT_EQ(value, "value  ");
    }

    TEST(StringUtilTest, RtrimRemovesOnlyTrailingWhitespace)
    {
        std::string value = "  value  ";

        Rtrim(value);

        EXPECT_EQ(value, "  value");
    }

    TEST(StringUtilTest, TrimOfOnlyWhitespaceGivesAnEmptyString)
    {
        std::string value = " \t \n ";

        Trim(value);

        EXPECT_TRUE(value.empty());
    }

    TEST(StringUtilTest, TrimCopiesLeaveTheSourceUntouched)
    {
        const std::string source = "  value  ";

        EXPECT_EQ(LtrimCopy(source), "value  ");
        EXPECT_EQ(RtrimCopy(source), "  value");
        EXPECT_EQ(TrimCopy(source), "value");
        EXPECT_EQ(source, "  value  ");
    }

    TEST(StringUtilTest, TrimCharsRemovesOnlyTheGivenCharacters)
    {
        std::string value = "._ a. b_ ._";

        TrimChars(value, "._ ");

        EXPECT_EQ(value, "a. b");
    }

    TEST(StringUtilTest, LtrimCharsAndRtrimCharsHonourTheGivenCharacters)
    {
        std::string leading = "--value--";
        std::string trailing = "--value--";

        LtrimChars(leading, "-");
        RtrimChars(trailing, "-");

        EXPECT_EQ(leading, "value--");
        EXPECT_EQ(trailing, "--value");
    }

    TEST(StringUtilTest, TrimCharsCopiesHonourTheGivenCharacters)
    {
        const std::string source = "**value**";

        EXPECT_EQ(LtrimCharsCopy(source, "*"), "value**");
        EXPECT_EQ(RtrimCharsCopy(source, "*"), "**value");
        EXPECT_EQ(TrimCharsCopy(source, "*"), "value");
    }

    TEST(StringUtilTest, TrimCharsOfOnlyGivenCharactersGivesAnEmptyString)
    {
        std::string value = "..__..";

        TrimChars(value, "._");

        EXPECT_TRUE(value.empty());
    }

    TEST(StringUtilTest, TrimCharsWithoutCharactersLeavesTheStringUntouched)
    {
        std::string value = "  value  ";

        TrimChars(value, "");

        EXPECT_EQ(value, "  value  ");
    }

    TEST(StringUtilTest, TrimHelpersCanBePassedToAlgorithms)
    {
        std::vector<std::string> values{" a ", "b\t"};
        const std::vector<std::string> sources{" c", "d "};
        std::vector<std::string> copies(sources.size());

        std::for_each(values.begin(), values.end(), Trim);
        std::transform(sources.begin(), sources.end(), copies.begin(), TrimCopy);

        EXPECT_EQ(values, (std::vector<std::string>{"a", "b"}));
        EXPECT_EQ(copies, (std::vector<std::string>{"c", "d"}));
    }

    TEST(StringUtilTest, TrimKeepsTheBytesOfMultiByteCharacters)
    {
        // U+00E0 is C3 A0 in UTF-8; A0 is a no-break space in Latin-1, which std::isspace could
        // remove under such a locale. U+00A0 is C2 A0 in UTF-8.
        std::string accented = " \xC3\xA0 ";
        std::string noBreakSpaces = "\xC2\xA0value\xC2\xA0";

        Trim(accented);
        Trim(noBreakSpaces);

        EXPECT_EQ(accented, "\xC3\xA0");
        EXPECT_EQ(noBreakSpaces, "\xC2\xA0value\xC2\xA0");
    }

    TEST(StringUtilTest, ToUpperConvertsOnlyLetters)
    {
        EXPECT_EQ(ToUpper("Hello, World 42!"), "HELLO, WORLD 42!");
        EXPECT_EQ(ToUpper(""), "");
    }

    TEST(StringUtilTest, ToLowerConvertsOnlyLetters)
    {
        EXPECT_EQ(ToLower("Hello, World 42!"), "hello, world 42!");
        EXPECT_EQ(ToLower(""), "");
    }

    TEST(StringUtilTest, InPlaceCaseConversionsAlterTheString)
    {
        std::string value = "MiXeD";

        ToUpperInPlace(value);
        EXPECT_EQ(value, "MIXED");

        ToLowerInPlace(value);
        EXPECT_EQ(value, "mixed");
    }

    TEST(StringUtilTest, CompareNoCaseIgnoresCase)
    {
        EXPECT_EQ(CompareNoCase("Value", "vALUE"), 0);
        EXPECT_LT(CompareNoCase("apple", "BANANA"), 0);
        EXPECT_GT(CompareNoCase("Banana", "apple"), 0);
        EXPECT_LT(CompareNoCase("abc", "ABCD"), 0);
    }

    TEST(StringUtilTest, AreStringEqualNoCaseIgnoresCase)
    {
        EXPECT_TRUE(AreStringEqualNoCase("Value", "vALUE"));
        EXPECT_TRUE(AreStringEqualNoCase("", ""));
        EXPECT_FALSE(AreStringEqualNoCase("value", "values"));
        EXPECT_FALSE(AreStringEqualNoCase("value", "valve"));
    }

    TEST(StringUtilTest, AreStringEqualNoCaseComparesNonAsciiBytes)
    {
        // "COM¹", the superscript one being C2 B9 in UTF-8
        EXPECT_TRUE(AreStringEqualNoCase("com\xC2\xB9", "COM\xC2\xB9"));
        EXPECT_FALSE(AreStringEqualNoCase("COM\xC2\xB9", "COM\xC2\xB2"));
    }

    TEST(StringUtilTest, IterableToStringJoinsElementsWithTheDelimiter)
    {
        const std::vector<int> numbers{1, 2, 3};
        const std::list<std::string> words{"a", "b"};

        EXPECT_EQ(IterableToString(numbers), "1,2,3");
        EXPECT_EQ(IterableToString(numbers, " - "), "1 - 2 - 3");
        EXPECT_EQ(IterableToString(words, ""), "ab");
    }

    TEST(StringUtilTest, IterableToStringOfEmptyOrSingleElementHasNoDelimiter)
    {
        EXPECT_EQ(IterableToString(std::vector<int>{}), "");
        EXPECT_EQ(IterableToString(std::vector<int>{7}, ", "), "7");
    }

    TEST(StringUtilTest, DoubleToStringGivesTheShortestTextWhichIsReadBackAsTheValue)
    {
        EXPECT_EQ(DoubleToString(21.5), "21.5");
        EXPECT_EQ(DoubleToString(0.1), "0.1");
        EXPECT_EQ(DoubleToString(-0.5), "-0.5");
        EXPECT_EQ(DoubleToString(21.540000915527344), "21.540000915527344");
    }

    TEST(StringUtilTest, DoubleToStringOfAWholeNumberHasNoDecimalPart)
    {
        EXPECT_EQ(DoubleToString(0.0), "0");
        EXPECT_EQ(DoubleToString(100000.0), "100000");
        EXPECT_EQ(DoubleToString(-42.0), "-42");
    }

    TEST(StringUtilTest, DoubleToStringNeverUsesAnExponent)
    {
        EXPECT_EQ(DoubleToString(0.0000001), "0.0000001");
        EXPECT_EQ(DoubleToString(1e21), "1000000000000000000000");
        EXPECT_EQ(DoubleToString(std::numeric_limits<double>::max()).size(), 309U);
        EXPECT_EQ(DoubleToString(std::numeric_limits<double>::denorm_min()).size(), 326U);
    }

    TEST(StringUtilTest, DoubleToStringIsReadBackAsTheSameValue)
    {
        const std::vector<double> values{1.0 / 3.0,
                                         123456789.123456789,
                                         -1e-10,
                                         std::numeric_limits<double>::min(),
                                         std::numeric_limits<double>::max(),
                                         std::numeric_limits<double>::denorm_min()};

        for (const double value : values)
        {
            const std::string text = DoubleToString(value);

            EXPECT_EQ(std::strtod(text.c_str(), nullptr), value) << text;
        }
    }

    TEST(StringUtilTest, DoubleToStringOfNonFiniteValues)
    {
        EXPECT_EQ(DoubleToString(std::numeric_limits<double>::quiet_NaN()), "nan");
        EXPECT_EQ(DoubleToString(std::numeric_limits<double>::infinity()), "inf");
        EXPECT_EQ(DoubleToString(-std::numeric_limits<double>::infinity()), "-inf");
    }

    /** @brief Number punctuation whose decimal separator is a comma, as in many countries */
    class CommaDecimalPoint : public std::numpunct<char>
    {
      protected:
        char do_decimal_point() const override
        {
            return ',';
        }
    };

    TEST(StringUtilTest, DoubleToStringKeepsTheDotWhateverTheLocaleIs)
    {
        const std::locale previousLocale =
            std::locale::global(std::locale(std::locale::classic(), new CommaDecimalPoint));
        std::ostringstream stream;
        stream << 1.5;
        const std::string streamText = stream.str();
        const std::string text = DoubleToString(1.5);
        std::locale::global(previousLocale);

        /* The streams use the locale: without it, this test would prove nothing */
        ASSERT_EQ(streamText, "1,5");
        EXPECT_EQ(text, "1.5");
    }

    TEST(StringUtilTest, BinToHexWritesLowerCaseDigits)
    {
        EXPECT_EQ(BinToHex(""), "");
        EXPECT_EQ(BinToHex("\xAB"), "ab");
        EXPECT_EQ(BinToHex("\x0F"), "0f");
        EXPECT_EQ(BinToHex("Hello"), "48656c6c6f");
    }

    TEST(StringUtilTest, BinToHexPadsEveryByteToTwoDigits)
    {
        EXPECT_EQ(BinToHex(std::string("\x01\x02\xFF\x0A", 4)), "0102ff0a");
        EXPECT_EQ(BinToHex(std::string("\x00\x00", 2)), "0000");
    }

    TEST(StringUtilTest, HexToBinDecodesBothCases)
    {
        EXPECT_EQ(HexToBin("48656c6c6f"), std::optional<std::string>("Hello"));
        EXPECT_EQ(HexToBin("48656C6C6F"), std::optional<std::string>("Hello"));
        EXPECT_EQ(HexToBin("00ff"), std::optional<std::string>(std::string("\x00\xFF", 2)));
    }

    TEST(StringUtilTest, HexToBinOfEmptyStringIsEmpty)
    {
        EXPECT_EQ(HexToBin(""), std::optional<std::string>(""));
    }

    TEST(StringUtilTest, HexToBinRejectsNonHexadecimalCharacters)
    {
        EXPECT_EQ(HexToBin("4g"), std::nullopt);
        EXPECT_EQ(HexToBin("0x41"), std::nullopt);
        EXPECT_EQ(HexToBin("41 42"), std::nullopt);
    }

    TEST(StringUtilTest, HexToBinRejectsAnOddNumberOfDigits)
    {
        EXPECT_EQ(HexToBin("abc"), std::nullopt);
        EXPECT_EQ(HexToBin("0"), std::nullopt);
    }

    TEST(StringUtilTest, HexToBinReversesBinToHex)
    {
        const std::string binary("\x00\x01\x12\x0F\xAB\xCD\xEF", 7);

        EXPECT_EQ(HexToBin(BinToHex(binary)), std::optional<std::string>(binary));
    }

    TEST(StringUtilTest, IsHexOnlyAcceptsOnlyHexadecimalDigits)
    {
        EXPECT_TRUE(IsHexOnly("0123456789abcdefABCDEF"));
        EXPECT_TRUE(IsHexOnly(""));
        EXPECT_FALSE(IsHexOnly("12g4"));
        EXPECT_FALSE(IsHexOnly("12 34"));
        EXPECT_FALSE(IsHexOnly("-1"));
    }

    TEST(StringUtilTest, IsValidIpAddressAcceptsDottedQuads)
    {
        EXPECT_TRUE(IsValidIpAddress("0.0.0.0"));
        EXPECT_TRUE(IsValidIpAddress("192.168.1.1"));
        EXPECT_TRUE(IsValidIpAddress("255.255.255.255"));
        EXPECT_TRUE(IsValidIpAddress("10.0.200.249"));
    }

    TEST(StringUtilTest, IsValidIpAddressRejectsOutOfRangeBytes)
    {
        EXPECT_FALSE(IsValidIpAddress("256.0.0.1"));
        EXPECT_FALSE(IsValidIpAddress("1.2.3.300"));
        EXPECT_FALSE(IsValidIpAddress("1.2.3.1000"));
    }

    TEST(StringUtilTest, IsValidIpAddressRejectsMalformedAddresses)
    {
        EXPECT_FALSE(IsValidIpAddress(""));
        EXPECT_FALSE(IsValidIpAddress("1.2.3"));
        EXPECT_FALSE(IsValidIpAddress("1.2.3.4.5"));
        EXPECT_FALSE(IsValidIpAddress("1.2.3."));
        EXPECT_FALSE(IsValidIpAddress("a.b.c.d"));
        EXPECT_FALSE(IsValidIpAddress(" 1.2.3.4"));
        EXPECT_FALSE(IsValidIpAddress("1.2.3.4 "));
        EXPECT_FALSE(IsValidIpAddress("1..3.4"));
    }

    TEST(StringUtilTest, IsValidIpAddressRejectsLeadingZeros)
    {
        EXPECT_FALSE(IsValidIpAddress("001.2.3.4"));
        EXPECT_FALSE(IsValidIpAddress("1.02.3.4"));
        EXPECT_FALSE(IsValidIpAddress("1.2.3.010"));
        EXPECT_TRUE(IsValidIpAddress("100.20.3.0"));
    }

    TEST(StringUtilTest, ToPrintableTextEscapesTheC0ControlsAndDelete)
    {
        EXPECT_EQ(ToPrintableText("a\nb"), "a\\x0Ab");
        EXPECT_EQ(ToPrintableText("\t\r\x1B[31m"), "\\x09\\x0D\\x1B[31m");
        EXPECT_EQ(ToPrintableText(std::string("a\0b", 3)), "a\\x00b");
        EXPECT_EQ(ToPrintableText("\x1F\x7F"), "\\x1F\\x7F");
    }

    TEST(StringUtilTest, ToPrintableTextEscapesTheC1ControlsInUtf8)
    {
        // U+009B is the 8 bits introducer of the terminal escape sequences, U+0080 and U+009F the
        // bounds of the C1 controls
        EXPECT_EQ(ToPrintableText("a\xC2\x9B[31m"), "a\\xC2\\x9B[31m");
        EXPECT_EQ(ToPrintableText("\xC2\x80\xC2\x9F"), "\\xC2\\x80\\xC2\\x9F");
    }

    TEST(StringUtilTest, ToPrintableTextKeepsThePrintableText)
    {
        EXPECT_EQ(ToPrintableText(""), "");
        EXPECT_EQ(ToPrintableText("dir\\file ~ 'a'.txt"), "dir\\file ~ 'a'.txt");
        // Accented letters, U+00A0 (C2 A0) next to the C1 controls, and a lone C2 byte at the end
        EXPECT_EQ(ToPrintableText("\xC3\xA9t\xC3\xA9\xC2\xA0\xE2\x82\xAC"),
                  "\xC3\xA9t\xC3\xA9\xC2\xA0\xE2\x82\xAC");
        EXPECT_EQ(ToPrintableText("a\xC2"), "a\xC2");
    }

    TEST(StringUtilTest, IsValidUtf8AcceptsValidSequences)
    {
        EXPECT_TRUE(IsValidUtf8(""));
        EXPECT_TRUE(IsValidUtf8("plain ASCII"));
        EXPECT_TRUE(IsValidUtf8("Temp\xC3\xA9rature"));   // U+00E9, 2 bytes
        EXPECT_TRUE(IsValidUtf8("\xE2\x82\xAC"));         // U+20AC, 3 bytes
        EXPECT_TRUE(IsValidUtf8("\xEF\xBF\xBF"));         // U+FFFF
        EXPECT_TRUE(IsValidUtf8("\xF0\x9F\x98\x80"));     // U+1F600, 4 bytes
        EXPECT_TRUE(IsValidUtf8("\xF4\x8F\xBF\xBF"));     // U+10FFFF, the last one
        EXPECT_TRUE(IsValidUtf8(std::string("a\0b", 3))); // a null byte is ASCII
    }

    TEST(StringUtilTest, IsValidUtf8RejectsOtherEncodings)
    {
        EXPECT_FALSE(IsValidUtf8("Temp\xE9rature")); // Latin-1 or Windows-1252
        EXPECT_FALSE(IsValidUtf8("\xFF\xFE"));       // UTF-16 byte order mark
    }

    TEST(StringUtilTest, IsValidUtf8RejectsMalformedSequences)
    {
        EXPECT_FALSE(IsValidUtf8("\x80"));                 // continuation byte without lead byte
        EXPECT_FALSE(IsValidUtf8("\xC3"));                 // truncated 2 bytes sequence
        EXPECT_FALSE(IsValidUtf8("\xE2\x82"));             // truncated 3 bytes sequence
        EXPECT_FALSE(IsValidUtf8("\xF0\x9F\x98"));         // truncated 4 bytes sequence
        EXPECT_FALSE(IsValidUtf8("\xC3\x28"));             // lead byte followed by ASCII
        EXPECT_FALSE(IsValidUtf8("\xF8\x88\x80\x80\x80")); // 5 bytes sequence
        EXPECT_FALSE(IsValidUtf8("\xFE"));
    }

    TEST(StringUtilTest, IsValidUtf8RejectsOverlongEncodings)
    {
        EXPECT_FALSE(IsValidUtf8("\xC0\xAF")); // '/' on 2 bytes
        EXPECT_FALSE(IsValidUtf8("\xC1\xBF"));
        EXPECT_FALSE(IsValidUtf8("\xE0\x80\xAF"));     // '/' on 3 bytes
        EXPECT_FALSE(IsValidUtf8("\xF0\x80\x80\xAF")); // '/' on 4 bytes
    }

    TEST(StringUtilTest, IsValidUtf8RejectsSurrogatesAndCodePointsBeyondUnicode)
    {
        EXPECT_FALSE(IsValidUtf8("\xED\xA0\x80"));     // U+D800
        EXPECT_FALSE(IsValidUtf8("\xED\xBF\xBF"));     // U+DFFF
        EXPECT_TRUE(IsValidUtf8("\xED\x9F\xBF"));      // U+D7FF, just before the surrogates
        EXPECT_FALSE(IsValidUtf8("\xF4\x90\x80\x80")); // U+110000
    }

    TEST(StringUtilTest, CountUtf8CodePointsCountsAsciiBytes)
    {
        EXPECT_EQ(CountUtf8CodePoints(""), 0U);
        EXPECT_EQ(CountUtf8CodePoints("plain ASCII"), 11U);
        EXPECT_EQ(CountUtf8CodePoints(std::string("a\0b", 3)), 3U); // a null byte is ASCII
    }

    TEST(StringUtilTest, CountUtf8CodePointsCountsAMultiByteSequenceOnce)
    {
        EXPECT_EQ(CountUtf8CodePoints("\xC3\xA9"), 1U);            // U+00E9 "é", 2 bytes
        EXPECT_EQ(CountUtf8CodePoints("\xE2\x82\xAC"), 1U);        // U+20AC "€", 3 bytes
        EXPECT_EQ(CountUtf8CodePoints("\xF0\x9F\x98\x80"), 1U);    // U+1F600, 4 bytes
        EXPECT_EQ(CountUtf8CodePoints("Temp\xC3\xA9rature"), 11U); // "Température"
        EXPECT_EQ(CountUtf8CodePoints("10 \xE2\x82\xAC \xF0\x9F\x98\x80"), 6U);
    }

    TEST(StringUtilTest, CountUtf8CodePointsCountsCodePointsNotGraphemes)
    {
        EXPECT_EQ(CountUtf8CodePoints("e\xCC\x81"), 2U); // decomposed "é": e + U+0301
        // Thumbs up U+1F44D followed by the skin tone modifier U+1F3FD
        EXPECT_EQ(CountUtf8CodePoints("\xF0\x9F\x91\x8D\xF0\x9F\x8F\xBD"), 2U);
    }

    TEST(StringUtilTest, CountUtf8CodePointsRejectsInvalidUtf8)
    {
        EXPECT_EQ(CountUtf8CodePoints("\x80"), std::nullopt);           // lone continuation byte
        EXPECT_EQ(CountUtf8CodePoints("abc\xE2\x82"), std::nullopt);    // truncated sequence
        EXPECT_EQ(CountUtf8CodePoints("\xC0\xAF"), std::nullopt);       // overlong '/'
        EXPECT_EQ(CountUtf8CodePoints("\xED\xA0\x80"), std::nullopt);   // surrogate U+D800
        EXPECT_EQ(CountUtf8CodePoints("Temp\xE9rature"), std::nullopt); // Latin-1
    }

    TEST(StringUtilTest, IsAsciiAcceptsThePrintableAscii)
    {
        EXPECT_TRUE(IsAscii(""));
        EXPECT_TRUE(IsAscii("Profile A/props.csv ~ 'a;b'"));
    }

    TEST(StringUtilTest, IsAsciiAcceptsTheControlCharacters)
    {
        EXPECT_TRUE(IsAscii(std::string("a\0b\n\t\x1B\x7F", 7)));
    }

    TEST(StringUtilTest, IsAsciiRejectsTheBytesAbove0x7F)
    {
        EXPECT_FALSE(IsAscii("\x80"));
        EXPECT_FALSE(IsAscii("\xC3\xA9t\xC3\xA9")); // "été" in UTF-8
        EXPECT_FALSE(IsAscii("10 \xE2\x82\xAC"));   // "10 €" in UTF-8
        EXPECT_FALSE(IsAscii("caf\xE9"));           // "café" in Latin-1
    }

    TEST(StringUtilTest, RemoveUtf8ByteOrderMarkRemovesTheOneStartingTheString)
    {
        const std::string byteOrderMark{UTF8_BYTE_ORDER_MARK};
        std::string text{byteOrderMark + "text"};

        EXPECT_EQ(&RemoveUtf8ByteOrderMark(text), &text);
        EXPECT_EQ(text, "text");
        EXPECT_EQ(RemoveUtf8ByteOrderMarkCopy(byteOrderMark), "");
    }

    TEST(StringUtilTest, RemoveUtf8ByteOrderMarkKeepsWhatIsNotABeginningByteOrderMark)
    {
        const std::string byteOrderMark{UTF8_BYTE_ORDER_MARK};

        EXPECT_EQ(RemoveUtf8ByteOrderMarkCopy(""), "");
        EXPECT_EQ(RemoveUtf8ByteOrderMarkCopy("text"), "text");
        EXPECT_EQ(RemoveUtf8ByteOrderMarkCopy("a" + byteOrderMark), "a" + byteOrderMark);
        EXPECT_EQ(RemoveUtf8ByteOrderMarkCopy(byteOrderMark + byteOrderMark + "a"),
                  byteOrderMark + "a");
        EXPECT_EQ(RemoveUtf8ByteOrderMarkCopy("\xEF\xBB\xBE"), "\xEF\xBB\xBE");
    }

    TEST(StringUtilTest, GetLastLineGivesNothingForAnEmptyText)
    {
        EXPECT_EQ(GetLastLine(""), "");
    }

    TEST(StringUtilTest, GetLastLineGivesNothingForATextOfLineEndsOnly)
    {
        EXPECT_EQ(GetLastLine("\n"), "");
        EXPECT_EQ(GetLastLine("\r"), "");
        EXPECT_EQ(GetLastLine("\r\n"), "");
        EXPECT_EQ(GetLastLine("\n\n\r\n\r"), "");
    }

    TEST(StringUtilTest, GetLastLineGivesTheOnlyLineWithoutItsLineEnd)
    {
        EXPECT_EQ(GetLastLine("abc"), "abc");
        EXPECT_EQ(GetLastLine("abc\n"), "abc");
        EXPECT_EQ(GetLastLine("abc\r"), "abc");
        EXPECT_EQ(GetLastLine("abc\r\n"), "abc");
    }

    TEST(StringUtilTest, GetLastLineGivesTheLastOfSeveralLinesEndedByLineFeeds)
    {
        EXPECT_EQ(GetLastLine("a\nb"), "b");
        EXPECT_EQ(GetLastLine("a\nb\n"), "b");
        EXPECT_EQ(GetLastLine("first\nsecond\nthird\n"), "third");
    }

    TEST(StringUtilTest, GetLastLineGivesTheLastOfSeveralLinesEndedByCarriageReturnsAndLineFeeds)
    {
        EXPECT_EQ(GetLastLine("a\r\nb"), "b");
        EXPECT_EQ(GetLastLine("a\r\nb\r\n"), "b");
        EXPECT_EQ(GetLastLine("first\r\nsecond\r\nthird\r\n"), "third");
    }

    TEST(StringUtilTest, GetLastLineTreatsALoneCarriageReturnAsALineEnd)
    {
        EXPECT_EQ(GetLastLine("a\rb"), "b");
        EXPECT_EQ(GetLastLine("a\rb\r"), "b");
    }

    TEST(StringUtilTest, GetLastLineSkipsTheEmptyLinesEndingTheText)
    {
        EXPECT_EQ(GetLastLine("a\nb\n\n"), "b");
        EXPECT_EQ(GetLastLine("a\nb\n\n\r\n"), "b");
        EXPECT_EQ(GetLastLine("a\r\nb\r\n\r\n\r\n"), "b");
    }

    TEST(StringUtilTest, GetLastLineKeepsTheEmptyLinesBeforeTheLastOne)
    {
        EXPECT_EQ(GetLastLine("a\n\n\nb"), "b");
        EXPECT_EQ(GetLastLine("\n\nabc"), "abc");
    }

    TEST(StringUtilTest, GetLastLineIgnoresTheLineEndsStartingTheText)
    {
        EXPECT_EQ(GetLastLine("\nabc"), "abc");
        EXPECT_EQ(GetLastLine("\r\n\r\nabc\r\n"), "abc");
        EXPECT_EQ(GetLastLine("\n\nabc\n\n"), "abc");
    }

    TEST(StringUtilTest, GetLastLineKeepsTheSpacesOfTheLine)
    {
        EXPECT_EQ(GetLastLine("a\n  two words \t \n"), "  two words \t ");
        EXPECT_EQ(GetLastLine("a\n \n"), " ");
    }

} // namespace
} // namespace act::text::StringUtil
