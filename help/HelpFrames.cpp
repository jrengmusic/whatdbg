#include <jam.h>

static bool writeHelpFrame (const jam::File& frameFile, const jam::String& documentName)
{
    jam::TerminalPage page { { BinaryData::fetcher }, jam::Strings { files::styleSheet } };
    auto document { jam::MarkdownDocument::parse (BinaryData::getString (documentName), documentName) };
    EXPECT (document != nullptr);
    page.setDocument (std::move (*document));
    jam::MemoryOutputStream frame {};
    page.writeToStream (frame);
    return frameFile.replaceWithText (frame.getView()).wasOk();
}

static bool writeEraseFrame (const jam::File& frameFile)
{
    jam::MemoryOutputStream frame {};
    jam::TerminalEncoder::writeEraseScreen (frame);
    return frameFile.replaceWithText (frame.getView()).wasOk();
}

class Application : public jam::ApplicationBase
{
public:
    Application() = default;

    const jam::String getApplicationName() override
    {
        return jam::String { ProjectInfo::projectName };
    }

    const jam::String getApplicationVersion() override
    {
        return jam::String { ProjectInfo::versionString };
    }

    void initialise (const jam::String&) override
    {
        static constexpr int folderIndex { 0 };
        static constexpr int eraseFileIndex { 1 };
        static constexpr int firstDocumentIndex { 2 };

        const auto arguments (getCommandLineParameterArray());
        EXPECT (arguments.size() > firstDocumentIndex);

        const jam::File folder { arguments.at (folderIndex) };
        const jam::File eraseFile { folder.getChildFile (arguments.at (eraseFileIndex)) };
        bool isWritten { writeEraseFrame (eraseFile) };

        for (int index { firstDocumentIndex }; index < arguments.size(); ++index)
        {
            const auto& documentName { arguments.at (index) };
            const auto frameFile { folder.getChildFile (documentName).withFileExtension (eraseFile.getFileExtension()) };
            isWritten = writeHelpFrame (frameFile, documentName) and isWritten;
        }

        setApplicationReturnValue (isWritten ? EXIT_SUCCESS : EXIT_FAILURE);
        quit();
    }

    void shutdown() override
    {
    }

private:
    JAM_DECLARE_NON_COPYABLE (Application)
};

START_JAM_APPLICATION (Application)
