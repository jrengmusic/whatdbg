#include "Whatdbg.h"

Whatdbg::Whatdbg()
    : isRunningAttachment (model.getParameters(), model.sessionTag, Id::isRunning, [this] (const jam::PropertyValue& value)
    {
        if (jam::PropertyConvert::toInt (value) == 0)
        {
            setApplicationReturnValue (model.getParameters().load<int> (model.sessionTag, Id::adapterExitCode));
            quit();
        }
    })
{
}

const jam::String Whatdbg::getApplicationName()
{
    return jam::String { ProjectInfo::projectName };
}

const jam::String Whatdbg::getApplicationVersion()
{
    return jam::String { ProjectInfo::versionString };
}

void Whatdbg::initialise (const jam::String&)
{
    processor.prepare (jam::File { getCommandLineParameterArray().at (0) });
}

void Whatdbg::shutdown()
{
}
