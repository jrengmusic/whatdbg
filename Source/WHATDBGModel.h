#pragma once
#include <jam.h>
#include "generated/Generated.h"

/** Model of the adapter: one property tree with a session row and an exception row.
 *
 *  Each parameter is a value of the debug state. The engine context writes the
 *  parameters with storeValue. The readiness context writes one of them, isInputClosed.
 */
class WHATDBGModel : public jam::Model,
                     public jam::Instance<WHATDBGModel>
{
public:
    /** Creates the session row and the exception row, and their parameters, at their default values. */
    WHATDBGModel();

    /** Type of the session row, from Id::session. */
    const jam::Identifier sessionTag { jam::Identifier::toType (Id::session) };

    /** Type of the exception row, from Id::exception. */
    const jam::Identifier exceptionTag { jam::Identifier::toType (Id::exception) };

private:
    JAM_DECLARE_NON_COPYABLE (WHATDBGModel)
};
