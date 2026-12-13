// Bradley Christensen - 2022-2026
#include "pch.h"
#include "Engine/Core/BinaryArchive.h"
#include "Engine/ECS/EntityID.h"
#include "Engine/Math/IntVec2.h"
#include "Engine/Math/Vec2.h"
#include "Engine/Renderer/Rgba8.h"
#include <gtest/gtest.h>
#include <array>
#include <cstdint>
#include <cstring>
#include <limits>
#include <optional>
#include <string>
#include <vector>



//----------------------------------------------------------------------------------------------------------------------
// BinaryArchive Unit Tests
//
namespace TestBinaryArchive
{
    enum class TestEnum : uint8_t
    {
        First,
        Second,
    };



    //------------------------------------------------------------------------------------------------------------------
    struct TestNested
    {
        void Serialize(BinaryArchive& archive)
        {
            archive.Serialize(m_name, m_value);
        }

        Name m_name = Name::Invalid;
        float m_value = 0.f;
    };



    //------------------------------------------------------------------------------------------------------------------
    struct TestValues
    {
        void Serialize(BinaryArchive& archive)
        {
            archive.Serialize(m_bool, m_int, m_double, m_enum, m_string, m_name, m_otherName, m_invalidName);
            archive.Serialize(m_entityID, m_invalidEntityID, m_vec, m_intVec, m_tint);
            archive.Serialize(m_setOptional, m_unsetOptional, m_vector, m_nestedVector, m_array);
        }

        bool m_bool = false;
        int m_int = 0;
        double m_double = 0.0;
        TestEnum m_enum = TestEnum::First;
        std::string m_string;
        Name m_name = Name::Invalid;
        Name m_otherName = Name::Invalid;
        Name m_invalidName = Name("NotInvalidYet");
        EntityID m_entityID = EntityID::Invalid;
        EntityID m_invalidEntityID = EntityID(1, 1);
        Vec2 m_vec = Vec2(0.f, 0.f);
        IntVec2 m_intVec = IntVec2(0, 0);
        Rgba8 m_tint;
        std::optional<int> m_setOptional;
        std::optional<int> m_unsetOptional = 5;
        std::vector<int> m_vector = { 9, 9, 9, 9 };
        std::vector<TestNested> m_nestedVector;
        std::array<int, 3> m_array = { 0, 0, 0 };
    };



    //------------------------------------------------------------------------------------------------------------------
    static TestValues MakeTestValues()
    {
        TestValues values;
        values.m_bool = true;
        values.m_int = -12345;
        values.m_double = 0.1;
        values.m_enum = TestEnum::Second;
        values.m_string = "Hello";
        values.m_name = Name("SomeName");
        values.m_otherName = Name("SomeOtherName");
        values.m_invalidName = Name::Invalid;
        values.m_entityID = EntityID(7, 3);
        values.m_invalidEntityID = EntityID::Invalid;
        values.m_vec = Vec2(1.1f, -2.2f);
        values.m_intVec = IntVec2(-3, 4);
        values.m_tint = Rgba8(1, 2, 3, 4);
        values.m_setOptional = 8;
        values.m_unsetOptional.reset();
        values.m_vector = { 1, 2 };
        values.m_nestedVector.resize(2);
        values.m_nestedVector[1].m_name = Name("SomeName");
        values.m_nestedVector[1].m_value = 6.f;
        values.m_array = { 3, 2, 1 };
        return values;
    }



    //------------------------------------------------------------------------------------------------------------------
    TEST(BinaryArchive, RoundTrip)
    {
        TestValues written = MakeTestValues();
        BinaryArchive writer;
        writer.Serialize(written);
        ASSERT_FALSE(writer.HasError());

        TestValues read;
        BinaryArchive reader(writer.GetBytes());
        reader.Serialize(read);
        ASSERT_FALSE(reader.HasError()) << reader.GetError();

        EXPECT_EQ(read.m_bool, true);
        EXPECT_EQ(read.m_int, -12345);
        EXPECT_EQ(read.m_double, 0.1);
        EXPECT_EQ(read.m_enum, TestEnum::Second);
        EXPECT_EQ(read.m_string, "Hello");
        EXPECT_EQ(read.m_name, Name("SomeName"));
        EXPECT_EQ(read.m_otherName, Name("SomeOtherName"));
        EXPECT_FALSE(read.m_invalidName.IsValid());
        EXPECT_EQ(read.m_entityID, EntityID(7, 3));
        EXPECT_EQ(read.m_invalidEntityID, EntityID::Invalid);
        EXPECT_EQ(read.m_vec.x, 1.1f);
        EXPECT_EQ(read.m_vec.y, -2.2f);
        EXPECT_EQ(read.m_intVec, IntVec2(-3, 4));
        EXPECT_EQ(read.m_tint.a, 4);
        EXPECT_EQ(read.m_setOptional, std::optional<int>(8));
        EXPECT_FALSE(read.m_unsetOptional.has_value());
        EXPECT_EQ(read.m_vector, std::vector<int>({ 1, 2 }));
        ASSERT_EQ(read.m_nestedVector.size(), 2u);
        EXPECT_EQ(read.m_nestedVector[1].m_name, Name("SomeName"));
        EXPECT_EQ(read.m_nestedVector[1].m_value, 6.f);
        EXPECT_EQ(read.m_array, (std::array<int, 3>{ 3, 2, 1 }));

        // Saving what was loaded gives the same bytes
        BinaryArchive rewriter;
        rewriter.Serialize(read);
        EXPECT_EQ(rewriter.GetBytes(), writer.GetBytes());
    }



    //------------------------------------------------------------------------------------------------------------------
    TEST(BinaryArchive, TruncatedDataIsAnErrorAtEveryLength)
    {
        TestValues written = MakeTestValues();
        BinaryArchive writer;
        writer.BeginSection("Values");
        writer.Serialize(written);
        writer.EndSection();
        std::vector<uint8_t> const bytes = writer.GetBytes();

        for (size_t length = 0; length < bytes.size(); ++length)
        {
            std::vector<uint8_t> truncatedBytes(bytes.begin(), bytes.begin() + length);
            BinaryArchive reader(truncatedBytes);
            TestValues read;
            reader.BeginSection("Values");
            reader.Serialize(read);
            reader.EndSection();
            EXPECT_TRUE(reader.HasError()) << "Length " << length;
        }
    }



    //------------------------------------------------------------------------------------------------------------------
    TEST(BinaryArchive, SectionsMustMatch)
    {
        int first = 1;
        int second = 2;
        BinaryArchive writer;
        writer.BeginSection("A");
        writer.Serialize(first, second);
        writer.EndSection();
        std::vector<uint8_t> const bytes = writer.GetBytes();

        BinaryArchive wrongName(bytes);
        wrongName.BeginSection("B");
        EXPECT_TRUE(wrongName.HasError());

        BinaryArchive readTooLittle(bytes);
        readTooLittle.BeginSection("A");
        readTooLittle.Serialize(first);
        readTooLittle.EndSection();
        EXPECT_TRUE(readTooLittle.HasError());

        BinaryArchive correct(bytes);
        correct.BeginSection("A");
        correct.Serialize(first, second);
        correct.EndSection();
        EXPECT_FALSE(correct.HasError()) << correct.GetError();
    }



    //------------------------------------------------------------------------------------------------------------------
    TEST(BinaryArchive, HugeArrayCountDoesNotAllocate)
    {
        uint32_t count = UINT32_MAX;
        BinaryArchive writer;
        writer.Serialize(count);

        std::vector<double> values;
        BinaryArchive reader(writer.GetBytes());
        reader.Serialize(values);
        EXPECT_TRUE(reader.HasError());
        EXPECT_TRUE(values.empty());
    }



    //------------------------------------------------------------------------------------------------------------------
    TEST(BinaryArchive, EmptyArchive)
    {
        BinaryArchive writer;
        EXPECT_TRUE(writer.IsWriting());
        EXPECT_FALSE(writer.IsReading());

        BinaryArchive reader(writer.GetBytes());
        EXPECT_TRUE(reader.IsReading());
        EXPECT_FALSE(reader.HasError()) << reader.GetError();

        int value = 5;
        reader.Serialize(value);
        EXPECT_TRUE(reader.HasError());
        EXPECT_EQ(value, 5);
    }



    //------------------------------------------------------------------------------------------------------------------
    TEST(BinaryArchive, EmptyContainersReplaceWhatWasThere)
    {
        std::string emptyString;
        std::vector<int> emptyVector;
        BinaryArchive writer;
        writer.Serialize(emptyString, emptyVector);

        std::string readString = "Old";
        std::vector<int> readVector = { 1, 2, 3 };
        BinaryArchive reader(writer.GetBytes());
        reader.Serialize(readString, readVector);
        ASSERT_FALSE(reader.HasError()) << reader.GetError();
        EXPECT_TRUE(readString.empty());
        EXPECT_TRUE(readVector.empty());
    }



    //------------------------------------------------------------------------------------------------------------------
    TEST(BinaryArchive, NumericLimits)
    {
        char writtenChar = 'z';
        uint8_t writtenUInt8 = UINT8_MAX;
        uint16_t writtenUInt16 = UINT16_MAX;
        int32_t writtenInt32 = INT32_MIN;
        uint32_t writtenUInt32 = UINT32_MAX;
        uint64_t writtenUInt64 = UINT64_MAX;
        float writtenFloat = std::numeric_limits<float>::denorm_min();
        float writtenInfinity = -std::numeric_limits<float>::infinity();
        double writtenDouble = std::numeric_limits<double>::max();
        BinaryArchive writer;
        writer.Serialize(writtenChar, writtenUInt8, writtenUInt16, writtenInt32, writtenUInt32, writtenUInt64);
        writer.Serialize(writtenFloat, writtenInfinity, writtenDouble);
        EXPECT_EQ(writer.GetBody().size(), 1u + 1u + 2u + 4u + 4u + 8u + 4u + 4u + 8u); // No padding

        char readChar = 0;
        uint8_t readUInt8 = 0;
        uint16_t readUInt16 = 0;
        int32_t readInt32 = 0;
        uint32_t readUInt32 = 0;
        uint64_t readUInt64 = 0;
        float readFloat = 0.f;
        float readInfinity = 0.f;
        double readDouble = 0.0;
        BinaryArchive reader(writer.GetBytes());
        reader.Serialize(readChar, readUInt8, readUInt16, readInt32, readUInt32, readUInt64);
        reader.Serialize(readFloat, readInfinity, readDouble);
        ASSERT_FALSE(reader.HasError()) << reader.GetError();

        EXPECT_EQ(readChar, writtenChar);
        EXPECT_EQ(readUInt8, writtenUInt8);
        EXPECT_EQ(readUInt16, writtenUInt16);
        EXPECT_EQ(readInt32, writtenInt32);
        EXPECT_EQ(readUInt32, writtenUInt32);
        EXPECT_EQ(readUInt64, writtenUInt64);
        EXPECT_EQ(readFloat, writtenFloat);
        EXPECT_EQ(readInfinity, writtenInfinity);
        EXPECT_EQ(readDouble, writtenDouble);
    }



    //------------------------------------------------------------------------------------------------------------------
    TEST(BinaryArchive, AnyNonzeroByteReadsAsTrue)
    {
        uint8_t byte = 200;
        BinaryArchive writer;
        writer.Serialize(byte);

        bool value = false;
        BinaryArchive reader(writer.GetBytes());
        reader.Serialize(value);
        EXPECT_FALSE(reader.HasError()) << reader.GetError();

        // Written back out it's a normal bool again
        BinaryArchive rewriter;
        rewriter.Serialize(value);
        EXPECT_EQ(rewriter.GetBody(), std::vector<uint8_t>({ 1 }));
    }



    //------------------------------------------------------------------------------------------------------------------
    // Names are only stored once each, in the order they were first used, so the bytes don't depend on the Name table
    //
    TEST(BinaryArchive, RepeatedNamesShareOneEntry)
    {
        Name first = Name("RepeatedNameTestA");
        Name second = Name("RepeatedNameTestB");
        BinaryArchive writer;
        writer.Serialize(second, first, second);

        std::vector<uint32_t> expectedIndices = { 0, 1, 0 };
        ASSERT_EQ(writer.GetBody().size(), expectedIndices.size() * sizeof(uint32_t));
        EXPECT_EQ(memcmp(writer.GetBody().data(), expectedIndices.data(), writer.GetBody().size()), 0);

        Name readNames[3];
        BinaryArchive reader(writer.GetBytes());
        reader.Serialize(readNames[0], readNames[1], readNames[2]);
        ASSERT_FALSE(reader.HasError()) << reader.GetError();
        EXPECT_EQ(readNames[0], second);
        EXPECT_EQ(readNames[1], first);
        EXPECT_EQ(readNames[2], second);
    }



    //------------------------------------------------------------------------------------------------------------------
    TEST(BinaryArchive, NameOutsideTheStringTable)
    {
        uint32_t tableIndex = 3; // The table is empty
        BinaryArchive writer;
        writer.Serialize(tableIndex);

        Name value = Name("Unchanged");
        BinaryArchive reader(writer.GetBytes());
        reader.Serialize(value);
        EXPECT_TRUE(reader.HasError());
        EXPECT_EQ(value, Name("Unchanged"));
    }



    //------------------------------------------------------------------------------------------------------------------
    // MAX_ENTITIES is different in debug and release, so this can't be saved as its actual value
    //
    TEST(BinaryArchive, InvalidEntityIDIsAFixedValue)
    {
        EntityID invalidID = EntityID::Invalid;
        BinaryArchive writer;
        writer.Serialize(invalidID);
        EXPECT_EQ(writer.GetBody(), std::vector<uint8_t>({ 0xFF, 0xFF, 0xFF, 0xFF }));
    }



    //------------------------------------------------------------------------------------------------------------------
    TEST(BinaryArchive, ReadsAfterAnErrorDoNothing)
    {
        int writtenInt = 1;
        BinaryArchive writer;
        writer.Serialize(writtenInt);

        double tooBig = 2.0;
        int readInt = 3;
        std::string readString = "Unchanged";
        std::vector<int> readVector = { 4 };
        std::optional<int> readOptional = 5;
        Name readName = Name("Unchanged");
        EntityID readID = EntityID(6, 7);
        BinaryArchive reader(writer.GetBytes());
        reader.Serialize(tooBig); // Error, only 4 of its 8 bytes are there
        reader.Serialize(readInt, readString, readVector, readOptional, readName, readID); // The int would have fit

        EXPECT_TRUE(reader.HasError());
        EXPECT_EQ(tooBig, 2.0);
        EXPECT_EQ(readInt, 3);
        EXPECT_EQ(readString, "Unchanged");
        EXPECT_EQ(readVector, std::vector<int>({ 4 }));
        EXPECT_EQ(readOptional, std::optional<int>(5));
        EXPECT_EQ(readName, Name("Unchanged"));
        EXPECT_EQ(readID, EntityID(6, 7));
    }



    //------------------------------------------------------------------------------------------------------------------
    TEST(BinaryArchive, OnlyTheFirstErrorIsKept)
    {
        BinaryArchive archive;
        archive.SetError("First");
        archive.SetError("Second");
        EXPECT_EQ(archive.GetError(), "First");
    }



    //------------------------------------------------------------------------------------------------------------------
    TEST(BinaryArchive, ErrorsSayWhichSectionTheyWereIn)
    {
        BinaryArchive inSection;
        inSection.BeginSection("SomeSection");
        inSection.SetError("Problem");
        EXPECT_EQ(inSection.GetError(), "SomeSection: Problem");

        BinaryArchive afterSection;
        afterSection.BeginSection("SomeSection");
        afterSection.EndSection();
        afterSection.SetError("Problem");
        EXPECT_EQ(afterSection.GetError(), "Problem");
    }



    //------------------------------------------------------------------------------------------------------------------
    TEST(BinaryArchive, SectionsAreFoundInTheBody)
    {
        int value = 7;
        BinaryArchive writer;
        writer.BeginSection("Empty");
        writer.EndSection();
        writer.BeginSection("Full");
        writer.Serialize(value);
        writer.EndSection();

        BinaryArchive reader(writer.GetBytes());
        reader.BeginSection("Empty");
        reader.EndSection();
        reader.BeginSection("Full");
        reader.Serialize(value);
        reader.EndSection();
        ASSERT_FALSE(reader.HasError()) << reader.GetError();

        for (BinaryArchive const* archive : { &writer, &reader })
        {
            std::vector<BinaryArchiveSection> const& sections = archive->GetSections();
            ASSERT_EQ(sections.size(), 2u);
            EXPECT_EQ(sections[0].m_name, "Empty");
            EXPECT_EQ(sections[0].m_begin, sections[0].m_end);
            EXPECT_EQ(sections[1].m_name, "Full");
            ASSERT_EQ(sections[1].m_end - sections[1].m_begin, sizeof(value));
            EXPECT_EQ(memcmp(archive->GetBody().data() + sections[1].m_begin, &value, sizeof(value)), 0);
        }
    }



    //------------------------------------------------------------------------------------------------------------------
    TEST(BinaryArchive, ReadingIntoTheNextSectionIsAnError)
    {
        int value = 1;
        BinaryArchive writer;
        writer.BeginSection("A");
        writer.Serialize(value);
        writer.EndSection();
        writer.BeginSection("B");
        writer.Serialize(value);
        writer.EndSection();

        BinaryArchive reader(writer.GetBytes());
        reader.BeginSection("A");
        reader.Serialize(value, value);
        reader.EndSection();
        EXPECT_TRUE(reader.HasError());
    }



    //------------------------------------------------------------------------------------------------------------------
    TEST(BinaryArchive, HugeStringLengthDoesNotAllocate)
    {
        uint32_t length = UINT32_MAX;
        BinaryArchive writer;
        writer.Serialize(length);

        std::string value = "Unchanged";
        BinaryArchive reader(writer.GetBytes());
        reader.Serialize(value);
        EXPECT_TRUE(reader.HasError());
        EXPECT_EQ(value, "Unchanged");
    }



    //------------------------------------------------------------------------------------------------------------------
    // Values that are all a fixed size are written together in one go, anything else is written one at a time
    //
    TEST(BinaryArchive, WritingTogetherMatchesWritingApart)
    {
        float number = 1.5f;
        uint8_t byte = 7;
        TestEnum enumValue = TestEnum::Second;
        Vec2 vec = Vec2(2.f, 3.f);
        Rgba8 tint = Rgba8(1, 2, 3, 4);
        Name name = Name("WrittenTogether");
        Name invalidName = Name::Invalid;
        std::array<Name, 3> names = { Name("WrittenApart"), Name::Invalid, Name("WrittenTogether") };
        std::array<int, 2> ints = { 5, 6 };

        BinaryArchive together;
        together.Serialize(number, byte, enumValue, vec, tint, name, invalidName, names, ints);

        BinaryArchive apart;
        apart.Serialize(number);
        apart.Serialize(byte);
        apart.Serialize(enumValue);
        apart.Serialize(vec);
        apart.Serialize(tint);
        apart.Serialize(name);
        apart.Serialize(invalidName);
        for (Name& element : names)
        {
            apart.Serialize(element);
        }
        for (int& element : ints)
        {
            apart.Serialize(element);
        }
        EXPECT_EQ(together.GetBytes(), apart.GetBytes());

        // A bool can't be written together with the rest
        bool boolean = true;
        BinaryArchive withBool;
        withBool.Serialize(boolean, number, byte, enumValue, vec, tint, name, invalidName, names, ints);
        std::vector<uint8_t> expectedBody = apart.GetBody();
        expectedBody.insert(expectedBody.begin(), 1);
        EXPECT_EQ(withBool.GetBody(), expectedBody);
    }



    //------------------------------------------------------------------------------------------------------------------
    // An archive can be reused, and nothing from before shows up in the new one
    //
    TEST(BinaryArchive, ClearStartsOver)
    {
        constexpr int numValues = 100'000;
        BinaryArchive reused;
        Name oldName = Name("ClearTestOld");
        reused.BeginSection("Old");
        reused.Serialize(oldName);
        for (int i = 0; i < numValues; ++i)
        {
            reused.Serialize(i);
        }
        reused.EndSection();
        EXPECT_GT(reused.GetBody().size(), numValues * sizeof(int));
        reused.SetError("Old error");

        reused.Clear();
        EXPECT_FALSE(reused.HasError());
        EXPECT_TRUE(reused.GetSections().empty());
        EXPECT_TRUE(reused.GetBody().empty());

        BinaryArchive fresh;
        Name newName = Name("ClearTestNew");
        int value = 5;
        reused.BeginSection("New");
        reused.Serialize(newName, value, oldName);
        reused.EndSection();
        fresh.BeginSection("New");
        fresh.Serialize(newName, value, oldName);
        fresh.EndSection();
        EXPECT_EQ(reused.GetBytes(), fresh.GetBytes());
    }



    //------------------------------------------------------------------------------------------------------------------
    TEST(BinaryArchive, ManyValuesRoundTrip)
    {
        constexpr int numValues = 100'000;
        BinaryArchive writer;
        for (int i = 0; i < numValues; ++i)
        {
            writer.Serialize(i);
        }
        EXPECT_EQ(writer.GetBody().size(), numValues * sizeof(int));

        BinaryArchive reader(writer.GetBytes());
        for (int i = 0; i < numValues; ++i)
        {
            int value = -1;
            reader.Serialize(value);
            ASSERT_EQ(value, i);
        }
        EXPECT_FALSE(reader.HasError()) << reader.GetError();
    }
}
