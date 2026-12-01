// Suite: a device's lifetime as its resources see it — counted while they live, writable ones apart,
// one count per resource however it moves, and a resource outliving its device seeing it gone and
// writing nothing. No device here: the OpenGL textures using it are checked by
// TestWorld/Tests/PaintTextureQuit.json.
#include <doctest.h>

#include "Core/OpaaxTypes.h"
#include "RHI/RHIDeviceLifetime.h"

using namespace Opaax;

TEST_SUITE("RHIDeviceLifetime")
{
    TEST_CASE("a link counts its resource while it lives, a writable one among the writable textures too")
    {
        RHIDeviceLifetime lDevice;
        CHECK(lDevice.IsAlive());
        CHECK(lDevice.GetLiveCount() == 0u);

        {
            RHIDeviceLink lPlain    = lDevice.MakeLink();
            RHIDeviceLink lWritable = lDevice.MakeLink();
            CHECK(lDevice.GetLiveCount() == 2u);
            CHECK(lDevice.GetWritableCount() == 0u);

            lWritable.CountWritable();
            lWritable.CountWritable();   // once only
            CHECK(lWritable.IsWritable());
            CHECK_FALSE(lPlain.IsWritable());
            CHECK(lDevice.GetWritableCount() == 1u);
            CHECK(lPlain.IsDeviceAlive());
        }

        CHECK(lDevice.GetLiveCount() == 0u);
        CHECK(lDevice.GetWritableCount() == 0u);
    }

    TEST_CASE("a moved link keeps one count, and a link moved over another lets the other go")
    {
        RHIDeviceLifetime lDevice;

        RHIDeviceLink lFirst = lDevice.MakeLink();
        lFirst.CountWritable();

        RHIDeviceLink lMoved(Move(lFirst));
        CHECK(lDevice.GetLiveCount() == 1u);
        CHECK(lDevice.GetWritableCount() == 1u);
        CHECK(lMoved.IsWritable());
        CHECK_FALSE(lFirst.IsDeviceAlive());   // moved from: holds nothing
        CHECK_FALSE(lFirst.IsWritable());

        RHIDeviceLink lOther = lDevice.MakeLink();
        CHECK(lDevice.GetLiveCount() == 2u);

        lOther = Move(lMoved);   // lOther's own count goes, lMoved's moves in
        CHECK(lDevice.GetLiveCount() == 1u);
        CHECK(lDevice.GetWritableCount() == 1u);
        CHECK(lOther.IsWritable());
    }

    TEST_CASE("a link outliving its device sees it gone, and the counts are not written after the end")
    {
        RHIDeviceLifetime lDevice;

        {
            RHIDeviceLink lLeaked = lDevice.MakeLink();
            lLeaked.CountWritable();
            REQUIRE(lDevice.GetLiveCount() == 1u);

            lDevice.End();
            CHECK_FALSE(lDevice.IsAlive());
            CHECK_FALSE(lLeaked.IsDeviceAlive());
        }

        // The link went after the end: the counts read what the device last saw.
        CHECK(lDevice.GetLiveCount() == 1u);
        CHECK(lDevice.GetWritableCount() == 1u);

        // Made after the end: neither alive nor counted.
        RHIDeviceLink lLate = lDevice.MakeLink();
        CHECK_FALSE(lLate.IsDeviceAlive());
        CHECK(lDevice.GetLiveCount() == 1u);
    }

    TEST_CASE("a link made without a device is never alive and counts nothing")
    {
        RHIDeviceLink lNone;
        CHECK_FALSE(lNone.IsDeviceAlive());

        lNone.CountWritable();
        CHECK_FALSE(lNone.IsWritable());
    }
}
