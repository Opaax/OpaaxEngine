#include "Application/Services/IDates.h"

namespace Opaax
{
    namespace
    {
        // =====================================================================
        // NullDates — the wall clock, used when no service is provided.
        // =====================================================================
        class NullDates final : public IDates
        {
        public:
            bool IsNull() const noexcept override { return true; }

            DateSource&       GetSource() override { return m_Source; }
            const DateSource& GetSource() const override { return m_Source; }

        private:
            DateSource m_Source;
        };
    }

    // =========================================================================
    // Type tag + null object (defined here so there is one of each).
    // =========================================================================
    ServiceTypeID IDates::StaticTypeID() noexcept
    {
        static const int s_Tag = 0;
        return reinterpret_cast<ServiceTypeID>(&s_Tag);
    }

    IDates& IDates::Null()
    {
        static NullDates s_Null;
        return s_Null;
    }
}
