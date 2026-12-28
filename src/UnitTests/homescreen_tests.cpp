// Home screen: the switch between Classic and New is the setting Ui.ClassicHome, true for classic. These check the game's own
// settings store (src/_Utility/ConfigurationStore.h): the choice is kept, it leaves the base screens' setting alone, and a setting
// that isn't there gives the default. Everything written goes to a file in the Windows temp folder. The game's config.json is never
// touched, and the registry is only read, at made-up names.
#include <memory>
#include <string>

#include "ConfigurationStore.h"
#include "newscreens.h"
#include "doctest/doctest.h"

namespace
{
  const char* const c_szUseOldUi = c_szClassicHomeSetting;
  const char* const c_szUseOldBaseUi = "Ui.UseOldBaseUi";

  // Made-up names: nothing creates them
  const char* const c_szNoSuchKey = "Software\\HeliumRunUnitTests-NoSuchKey-5D0C7A1E";
  const char* const c_szNoSuchValue = "HeliumRunUnitTests-NoSuchValue-5D0C7A1E";

  // A settings file of the test's own in the Windows temp folder. It isn't there at first, and is deleted at the end.
  class TempSettingsFile
  {
  public:
    TempSettingsFile()
    {
      char szFolder[MAX_PATH + 1] = "";
      char szFile[MAX_PATH] = "";
      const DWORD cch = GetTempPathA(sizeof(szFolder), szFolder);
      REQUIRE(cch > 0);
      REQUIRE(cch < sizeof(szFolder));
      REQUIRE(GetTempFileNameA(szFolder, "hrh", 0, szFile) != 0); // makes an empty file, so that the name is ours alone
      m_path = szFile;
      DeleteFileA(m_path.c_str());
    }

    ~TempSettingsFile()
    {
      DeleteFileA(m_path.c_str());
    }

    TempSettingsFile(const TempSettingsFile&) = delete;
    TempSettingsFile& operator=(const TempSettingsFile&) = delete;

    bool Exists() const
    {
      return GetFileAttributesA(m_path.c_str()) != INVALID_FILE_ATTRIBUTES;
    }

    // A new store, which reads the file again: what the next start of the game does
    std::shared_ptr<IConfigurationStore> Open() const
    {
      return CreateJsonConfigurationStore(m_path);
    }

    // The same, set up as the game does it, with the registry behind the file; here at a key that isn't there
    std::shared_ptr<IConfigurationStore> OpenWithRegistryBehind() const
    {
      return std::make_shared<FallbackConfigurationStore>(
        Open(), std::make_shared<RegistryConfigurationStore>(HKEY_CURRENT_USER, c_szNoSuchKey));
    }

    void Save(const char* szKey, bool bValue) const
    {
      std::shared_ptr<IConfigurationStore> pstore = Open();
      pstore->SetBool(szKey, bValue);
      pstore->Commit();
    }

  private:
    std::string m_path;
  };
}

TEST_SUITE("Home screen")
{
  TEST_CASE("with no settings file the home screen is new")
  {
    TempSettingsFile file;
    REQUIRE_FALSE(file.Exists());

    CHECK_FALSE(file.Open()->ReadBool(c_szUseOldUi, false)); // false is the default the game uses
    CHECK_FALSE(file.OpenWithRegistryBehind()->ReadBool(c_szUseOldUi, false));
    CHECK_FALSE(file.Exists()); // reading makes no file
  }

  // The standard version of the game writes this at every start, in the same file
  TEST_CASE("who comes from the standard version gets the new home screen too")
  {
    TempSettingsFile file;
    file.Save("Ui.UseOldUi", true);
    CHECK_FALSE(file.Open()->ReadBool(c_szUseOldUi, false));
    CHECK(std::string(c_szHudStyleSetting) != "StyleHUD");
  }

  // Each is read with the opposite default too, so that a default can't pass for the saved choice
  TEST_CASE("the choice is still there when the file is read again: new, then classic")
  {
    TempSettingsFile file;

    file.Save(c_szUseOldUi, false);
    REQUIRE(file.Exists());
    CHECK_FALSE(file.Open()->ReadBool(c_szUseOldUi, true));
    CHECK_FALSE(file.Open()->ReadBool(c_szUseOldUi, false));
    CHECK_FALSE(file.OpenWithRegistryBehind()->ReadBool(c_szUseOldUi, true));

    file.Save(c_szUseOldUi, true);
    CHECK(file.Open()->ReadBool(c_szUseOldUi, false));
    CHECK(file.Open()->ReadBool(c_szUseOldUi, true));
    CHECK(file.OpenWithRegistryBehind()->ReadBool(c_szUseOldUi, false));
  }

  TEST_CASE("changing the home screen leaves the base screens' setting as it was")
  {
    for (const bool bOldBaseUi : { true, false })
    {
      CAPTURE(bOldBaseUi);
      TempSettingsFile file;
      file.Save(c_szUseOldBaseUi, bOldBaseUi);

      for (const bool bOldUi : { false, true })
      {
        CAPTURE(bOldUi);
        file.Save(c_szUseOldUi, bOldUi);

        std::shared_ptr<IConfigurationStore> pstore = file.Open();
        CHECK(pstore->ReadBool(c_szUseOldUi, !bOldUi) == bOldUi);
        CHECK(pstore->ReadBool(c_szUseOldBaseUi, !bOldBaseUi) == bOldBaseUi);
      }
    }
  }

  TEST_CASE("a value that isn't in the registry gives the default")
  {
    // The key is there, the value isn't
    RegistryConfigurationStore store(HKEY_CURRENT_USER, "Software");
    CHECK(store.ReadBool(c_szNoSuchValue, true));
    CHECK_FALSE(store.ReadBool(c_szNoSuchValue, false));
    CHECK(store.ReadString(c_szNoSuchValue, "the default") == "the default");
  }

  TEST_CASE("a registry key that isn't there gives the default")
  {
    RegistryConfigurationStore store(HKEY_CURRENT_USER, c_szNoSuchKey);
    CHECK(store.ReadBool(c_szUseOldUi, true));
    CHECK_FALSE(store.ReadBool(c_szUseOldUi, false));
    CHECK(store.ReadString(c_szUseOldUi, "the default") == "the default");
  }
}
