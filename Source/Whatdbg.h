#pragma once
#include <jam.h>
#include "WHATDBGModel.h"
#include "Processor.h"

class Whatdbg : public jam::ApplicationBase
{
public:
    Whatdbg();

    /** Returns the project name from ProjectInfo.
     *
     *  @return The project name.
     */
    const jam::String getApplicationName() override;

    /** Returns the version string from ProjectInfo.
     *
     *  @return The version string.
     */
    const jam::String getApplicationVersion() override;

    void initialise (const jam::String& commandLine) override;

    /** Does nothing. The member destructors release the session. */
    void shutdown() override;

private:
    /** The model. Its parameters hold the debug state, and the attachment reads them. */
    WHATDBGModel model;

    Processor processor;

    /** Sets the exit code and quits the application when the isRunning parameter becomes 0. */
    jam::Parameters::Attachment isRunningAttachment;

    JAM_DECLARE_NON_COPYABLE (Whatdbg)
};
