#pragma once

#include "Application/Services/IAppService.h"
#include "Core/Time/DateSource.h"

namespace Opaax
{
    // =============================================================================
    // IDates — where the app reads the date and time of day: the wall clock, or a date a test pinned
    //   (time.date), so a menu showing today shows the same text every run. The UI canvases read it
    //   (UICanvas::SetDates).
    // =============================================================================
    class IDates : public IAppService
    {
    public:
        OPAAX_SERVICE_TYPE(IDates)

        /** The source every reader shares: pin it, unpin it, read Now() from it. */
        virtual DateSource&       GetSource()       = 0;
        virtual const DateSource& GetSource() const = 0;

        //----- null object ----------------------------------------------------
        /** The wall clock, with nothing pinned. */
        static IDates& Null();
    };

    // =============================================================================
    // Dates — the app's one date source.
    // =============================================================================
    class Dates final : public IDates
    {
    public:
        DateSource&       GetSource() override { return m_Source; }
        const DateSource& GetSource() const override { return m_Source; }

    private:
        DateSource m_Source;
    };
}
