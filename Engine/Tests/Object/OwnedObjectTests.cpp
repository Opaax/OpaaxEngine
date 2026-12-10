// Suite: lists of owned objects (Object/OwnedObject.h) — a TDynArray<TStrongObjectPtr<T>> property saved
// with its asset, read as new objects, edited through IPropertyList, undone through AssetDocument.
#include <doctest.h>

#include "Editor/Assets/AssetDocument.hpp"
#include "Object/ObjectClassRegistry.h"
#include "Resources/Asset/Asset.h"

using namespace Opaax;

namespace OwnedObjectTestTypes
{
    class OwnedStep : public Object
    {
        OPAAX_ABSTRACT_OBJECT(OwnedStep, Object)

    public:
        bool bEnabled = true;
        OPAAX_PROPERTIES(OwnedStep, OPAAX_PROP(bEnabled))
    };

    class OwnedWait final : public OwnedStep
    {
        OPAAX_OBJECT(OwnedWait, OwnedStep)

    public:
        float Seconds = 1.f;
        Int32 Loads   = 0;
        OPAAX_PROPERTIES(OwnedWait, OPAAX_PROP(Seconds))

        void PostLoad() override { ++Loads; }
    };

    /** Owns steps of its own: lists nest. */
    class OwnedRepeat final : public OwnedStep
    {
        OPAAX_OBJECT(OwnedRepeat, OwnedStep)

    public:
        Int32                                  Times = 2;
        TDynArray<TStrongObjectPtr<OwnedStep>> Steps;
        OPAAX_PROPERTIES(OwnedRepeat, OPAAX_PROP(Times), OPAAX_PROP(Steps))
    };

    class OwnedRecipe final : public Asset
    {
        OPAAX_OBJECT(OwnedRecipe, Asset)

    public:
        TDynArray<TStrongObjectPtr<OwnedStep>> Steps;
        OPAAX_PROPERTIES(OwnedRecipe, OPAAX_PROP(Steps))
    };
}

using namespace OwnedObjectTestTypes;

namespace
{
    struct Fixture
    {
        ObjectClassRegistry Classes;

        Fixture()
        {
            Classes.Register<OwnedStep>();
            Classes.Register<OwnedWait>();
            Classes.Register<OwnedRepeat>();
            Classes.Register<OwnedRecipe>();
        }

        /** A wait, then a repeat holding a wait. */
        TStrongObjectPtr<OwnedRecipe> MakeRecipe() const
        {
            TStrongObjectPtr<OwnedWait> lWait = NewObject<OwnedWait>();
            lWait->Seconds  = 2.5f;
            lWait->bEnabled = false;

            TStrongObjectPtr<OwnedRepeat> lRepeat = NewObject<OwnedRepeat>();
            lRepeat->Times = 7;
            lRepeat->Steps.emplace_back(NewObject<OwnedWait>());

            TStrongObjectPtr<OwnedRecipe> lRecipe = NewObject<OwnedRecipe>();
            lRecipe->Steps.emplace_back(lWait);
            lRecipe->Steps.emplace_back(lRepeat);
            return lRecipe;
        }

        TDynArray<OpaaxString> BadFields(const char* InJson, OwnedRecipe& OutRecipe) const
        {
            TDynArray<OpaaxString> lBad;
            OwnedRecipe::StaticClass().ReadProperties(OutRecipe, nlohmann::json::parse(InJson), &lBad, &Classes);
            return lBad;
        }
    };
}

TEST_CASE("Owned objects: saved with their class, read back with their values, lists inside lists too")
{
    const Fixture        lFixture;
    const ObjectClass&   lClass = OwnedRecipe::StaticClass();
    const nlohmann::json lJson  = lClass.WriteProperties(*lFixture.MakeRecipe());

    CHECK(lJson["Steps"][0]["Class"] == "OwnedWait");
    CHECK(lJson["Steps"][0]["Properties"]["Seconds"] == 2.5f);

    OwnedRecipe            lRead;
    TDynArray<OpaaxString> lBad;
    REQUIRE(lClass.ReadProperties(lRead, lJson, &lBad, &lFixture.Classes));
    CHECK(lBad.empty());
    REQUIRE(lRead.Steps.size() == 2);

    const OwnedWait* lWait = Cast<OwnedWait>(lRead.Steps[0].Get());
    REQUIRE(lWait != nullptr);
    CHECK(lWait->Seconds == 2.5f);
    CHECK_FALSE(lWait->bEnabled);
    CHECK(lWait->Loads == 1);

    const OwnedRepeat* lRepeat = Cast<OwnedRepeat>(lRead.Steps[1].Get());
    REQUIRE(lRepeat != nullptr);
    CHECK(lRepeat->Times == 7);
    CHECK(lRepeat->Steps.size() == 1);

    CHECK(lClass.WriteProperties(lRead) == lJson);
}

TEST_CASE("Owned objects: reading makes new ones; whoever holds an old one keeps it unchanged")
{
    const Fixture                       lFixture;
    const TStrongObjectPtr<OwnedRecipe> lRecipe = lFixture.MakeRecipe();
    const TStrongObjectPtr<OwnedStep>   lHeld   = lRecipe->Steps[0];

    nlohmann::json lJson = OwnedRecipe::StaticClass().WriteProperties(*lRecipe);
    lJson["Steps"][0]["Properties"]["Seconds"] = 9.f;
    OwnedRecipe::StaticClass().ReadProperties(*lRecipe, lJson, nullptr, &lFixture.Classes);

    CHECK_FALSE(lRecipe->Steps[0] == lHeld);
    CHECK(Cast<OwnedWait>(lRecipe->Steps[0].Get())->Seconds == 9.f);
    CHECK(Cast<OwnedWait>(lHeld.Get())->Seconds == 2.5f);
}

TEST_CASE("Owned objects: a class that does not fit is refused by its place, and leaves no hole")
{
    const Fixture lFixture;
    OwnedRecipe   lRecipe;

    const char* const k_Refused[] = {
        R"({ "Steps": [ { "Class": "OwnedWait" }, { "Class": "Nobody" } ] })",
        R"({ "Steps": [ { "Class": "OwnedWait" }, { "Class": "OwnedStep" } ] })",     // abstract
        R"({ "Steps": [ { "Class": "OwnedWait" }, { "Class": "OwnedRecipe" } ] })",   // not a step
        R"({ "Steps": [ { "Class": "OwnedWait" }, null ] })",
    };
    for (const char* lText : k_Refused)
    {
        const TDynArray<OpaaxString> lBad = lFixture.BadFields(lText, lRecipe);
        REQUIRE(lBad.size() == 1);
        CHECK(lBad[0] == "Steps[1]");
        CHECK(lRecipe.Steps.size() == 1);
    }

    const TDynArray<OpaaxString> lBad =
        lFixture.BadFields(R"({ "Steps": [ { "Class": "OwnedWait", "Properties": { "Seconds": "x" } } ] })", lRecipe);
    REQUIRE(lBad.size() == 1);
    CHECK(lBad[0] == "Steps[0].Seconds");

    // Without the classes nothing can be made: said, not skipped.
    TDynArray<OpaaxString> lNoClasses;
    OwnedRecipe::StaticClass().ReadProperties(lRecipe, nlohmann::json::parse(R"({ "Steps": [ { "Class": "OwnedWait" } ] })"),
                                              &lNoClasses);
    CHECK(lNoClasses.size() == 1);
}

TEST_CASE("Owned objects: edited through the property list")
{
    OwnedRecipe                                lRecipe;
    TPropertyList<TStrongObjectPtr<OwnedStep>> lList(lRecipe.Steps);

    CHECK(lList.GetObjectClass() == &OwnedStep::StaticClass());

    lList.Add();   // abstract: there is no default step
    CHECK(lList.Count() == 0);

    lList.AddObject(OwnedWait::StaticClass());
    lList.AddObject(OwnedRepeat::StaticClass());
    lList.AddObject(OwnedRecipe::StaticClass());
    REQUIRE(lList.Count() == 2);
    CHECK(OpaaxStringView(lList.GetElementTitle(0)) == "OwnedWait");

    lList.Swap(0, 1);
    CHECK(OpaaxStringView(lList.GetElementTitle(0)) == "OwnedRepeat");

    lList.RemoveAt(0);
    CHECK(lList.Count() == 1);

    // A list of values is as it was.
    TDynArray<Int32>     lNumbers;
    TPropertyList<Int32> lPlain(lNumbers);
    lPlain.Add();
    CHECK(lPlain.Count() == 1);
    CHECK(lPlain.GetObjectClass() == nullptr);
    CHECK(lPlain.GetElementTitle(0) == nullptr);
}

TEST_CASE("Owned objects: an asset document edits them, marks them dirty and undoes")
{
    const Fixture lFixture;

    TUniquePtr<Editor::AssetDocument> lDocument =
        Editor::AssetDocument::Create(OpaaxString("Recipe.opaaxasset"), OwnedRecipe::StaticClass(), lFixture.Classes);
    REQUIRE(lDocument != nullptr);
    lDocument->MarkSaved();

    const nlohmann::json lBefore = lDocument->GetProperties();
    OwnedRecipe* lRecipe = Cast<OwnedRecipe>(lDocument->GetAsset());
    lRecipe->Steps.emplace_back(NewObject<OwnedWait>());
    CHECK(lDocument->IsDirty());
    const nlohmann::json lAfter = lDocument->GetProperties();

    CHECK(lDocument->SetProperties(lBefore));
    CHECK(lRecipe->Steps.empty());
    CHECK_FALSE(lDocument->IsDirty());

    CHECK(lDocument->SetProperties(lAfter));
    REQUIRE(lRecipe->Steps.size() == 1);

    // Refused whole: the steps stay.
    OpaaxString lError;
    CHECK_FALSE(lDocument->SetProperties(nlohmann::json::parse(R"({ "Steps": [ { "Class": "Nobody" } ] })"), &lError));
    CHECK(lError.Contains("Steps[0]"));
    CHECK(lRecipe->Steps.size() == 1);
}
