#include "pch.h"
#include "Training.h"
#include "scriptpopup.h"

//////////////////////////////////////////////////////////////////////////////
//
// Training Screen
//
//////////////////////////////////////////////////////////////////////////////

TRef<ModifiableNumber>  g_pnumberMissionNumber;

// What the classic screen and the new one both do
class TrainingScreenBase :
    public Screen, 
    public TrekClientEventSink
{
protected:
    static  int                         m_iMissionNext;

    bool OnButtonBack()
    {
        GetWindow()->screen(ScreenIDIntroScreen);
        return false;
    }

    // The one that g_pnumberMissionNumber says, starting with its slides
    void LaunchMission()
    {
        // here we mark the fact that a training mission has been launched
        GetConfiguration()->SetBoolValue("Ui.ShowStartupTrainingSuggestion", false);

        // check to see which mission this is, and advance to the next mission
        int iMission = static_cast<int> (g_pnumberMissionNumber->GetValue ());
        if (iMission == m_iMissionNext)
        {
            m_iMissionNext++;
			// TM7 does not exist anymore, and there is nothing after TM8. After TM6 always select TM8. 
            if (m_iMissionNext >= Training::c_TM_7_Live)
                m_iMissionNext = Training::c_TM_8_Nanite;
        }

        // check to see which mission this is
        switch (iMission)
        {
            case Training::c_TM_1_Introduction:
                GetWindow ()->screen (ScreenIDPostTrainSlideshow);
                break;
            case Training::c_TM_2_Basic_Flight:
            case Training::c_TM_3_Basic_Weaponry:
            case Training::c_TM_4_Enemy_Engagement:
            case Training::c_TM_5_Command_View:
            case Training::c_TM_6_Practice_Arena:
            case Training::c_TM_8_Nanite:
                // note that the training slideshow can get the mission number from the global
                // value when subsequently launching.
                GetWindow()->screen(ScreenIDTrainSlideshow);
                break;
        }
    }

    void OnEnterMission (void)
    {
        debugf ("Game has started!\n");

        // set the cluster
        GetWindow ()->SetCluster (trekClient.GetShip ()->GetCluster ());

        // switch to the combat screen
        GetWindow ()->screen (ScreenIDCombat);

        // set the station so we don't launch in a lifepod
        IstationIGC*    pstation = trekClient.GetShip ()->GetStation();
        if (pstation)
            trekClient.ReplaceLoadout (pstation);
    }
};

class TrainingScreen :
    public TrainingScreenBase, 
    public EventTargetContainer<TrainingScreen>,
    public IItemEvent::Sink
{
private:
    TRef<Pane>                          m_ppane;
    TRef<ButtonPane>                    m_pbuttonBack;
    TRef<ButtonPane>                    m_pbuttonTrainMission1;
    TRef<ButtonPane>                    m_pbuttonTrainMission2;
    TRef<ButtonPane>                    m_pbuttonTrainMission3;
    TRef<ButtonPane>                    m_pbuttonTrainMission4;
    TRef<ButtonPane>                    m_pbuttonTrainMission5;
    TRef<ButtonPane>                    m_pbuttonTrainMission6;
	//TM7 removed
	TRef<ButtonPane>                    m_pbuttonTrainMission8; //TheBored 06-JUL-07: nanite mission
    TRef<ButtonPane>                    m_pbuttonTrain;

public:
    TrainingScreen(Modeler* pmodeler)
    {
        //
        // exports
        //

        TRef<INameSpace> pnsTrainingData = pmodeler->CreateNameSpace("trainingdata", pmodeler->GetNameSpace("gamepanes"));

        pnsTrainingData->AddMember("missionNumber", g_pnumberMissionNumber = new ModifiableNumber(m_iMissionNext));

        // Load the members from MDL

        TRef<INameSpace> pns = pmodeler->GetNameSpace("TrainingScreen");

        CastTo(m_ppane,                     pns->FindMember("screen"                    ));
        CastTo(m_pbuttonBack,               pns->FindMember("backButtonPane"            ));
        CastTo(m_pbuttonTrainMission1,      pns->FindMember("trainMission1ButtonPane"   ));
        CastTo(m_pbuttonTrainMission2,      pns->FindMember("trainMission2ButtonPane"   ));
        CastTo(m_pbuttonTrainMission3,      pns->FindMember("trainMission3ButtonPane"   ));
        CastTo(m_pbuttonTrainMission4,      pns->FindMember("trainMission4ButtonPane"   ));
        CastTo(m_pbuttonTrainMission5,      pns->FindMember("trainMission5ButtonPane"   ));
        CastTo(m_pbuttonTrainMission6,      pns->FindMember("trainMission6ButtonPane"   ));
		//TM7 removed
		CastTo(m_pbuttonTrainMission8,      pns->FindMember("trainMission8ButtonPane"   )); //TheBored 06-JUL-07: nanite mission
        CastTo(m_pbuttonTrain,              pns->FindMember("trainButtonPane"           ));

        pmodeler->UnloadNameSpace("TrainingScreen");

        //
        // buttons
        //

		// mdvalley: Pointers, Classes, and bears, oh my!
        AddEventTarget(&TrainingScreen::OnButtonBack, m_pbuttonBack->GetEventSource());
        AddEventTarget(&TrainingScreen::OnButtonTrain, m_pbuttonTrain->GetEventSource());
        AddEventTarget(&TrainingScreen::OnButtonTrainMission1, m_pbuttonTrainMission1->GetEventSource());
        AddEventTarget(&TrainingScreen::OnButtonTrainMission2, m_pbuttonTrainMission2->GetEventSource());
        AddEventTarget(&TrainingScreen::OnButtonTrainMission3, m_pbuttonTrainMission3->GetEventSource());
        AddEventTarget(&TrainingScreen::OnButtonTrainMission4, m_pbuttonTrainMission4->GetEventSource());
        AddEventTarget(&TrainingScreen::OnButtonTrainMission5, m_pbuttonTrainMission5->GetEventSource());
        AddEventTarget(&TrainingScreen::OnButtonTrainMission6, m_pbuttonTrainMission6->GetEventSource());
		//TM7 removed
		AddEventTarget(&TrainingScreen::OnButtonTrainMission8, m_pbuttonTrainMission8->GetEventSource()); //TheBored 06-JUL-07: nanite mission

        //
        // buttons
        //

        AddEventTarget(&TrainingScreen::OnButtonTrain, m_pbuttonTrainMission1->GetDoubleClickEventSource());
        AddEventTarget(&TrainingScreen::OnButtonTrain, m_pbuttonTrainMission2->GetDoubleClickEventSource());
        AddEventTarget(&TrainingScreen::OnButtonTrain, m_pbuttonTrainMission3->GetDoubleClickEventSource());
        AddEventTarget(&TrainingScreen::OnButtonTrain, m_pbuttonTrainMission4->GetDoubleClickEventSource());
        AddEventTarget(&TrainingScreen::OnButtonTrain, m_pbuttonTrainMission5->GetDoubleClickEventSource());
        AddEventTarget(&TrainingScreen::OnButtonTrain, m_pbuttonTrainMission6->GetDoubleClickEventSource());
		//TM7 removed
		AddEventTarget(&TrainingScreen::OnButtonTrain, m_pbuttonTrainMission8->GetDoubleClickEventSource()); //TheBored 06-JUL-07: nanite mission

        // hilite the current mission
		CheckButton(m_iMissionNext);
        m_pbuttonTrain->SetChecked (true);
//#ifdef _DEBUG
		if (bStartTraining) {
			g_pnumberMissionNumber->SetValue(Training::c_TM_10_Free_Flight);
			OnButtonTrain();
		}
//#endif
    }

    ~TrainingScreen()
    {
    }

	void CheckButton(const int iMission)
	{
		// uncheck everything.
		m_pbuttonTrainMission1->SetChecked(false);
		m_pbuttonTrainMission2->SetChecked(false);
		m_pbuttonTrainMission3->SetChecked(false);
		m_pbuttonTrainMission4->SetChecked(false);
		m_pbuttonTrainMission5->SetChecked(false);
		m_pbuttonTrainMission6->SetChecked(false);
		//TM7 removed
		m_pbuttonTrainMission8->SetChecked(false);

		// check the mission
		switch (iMission)
		{
			case Training::c_TM_1_Introduction:
				m_pbuttonTrainMission1->SetChecked(true);
				break;
			case Training::c_TM_2_Basic_Flight:
				m_pbuttonTrainMission2->SetChecked(true);
				break;
			case Training::c_TM_3_Basic_Weaponry:
				m_pbuttonTrainMission3->SetChecked(true);
				break;
			case Training::c_TM_4_Enemy_Engagement:
				m_pbuttonTrainMission4->SetChecked(true);
				break;
			case Training::c_TM_5_Command_View:
				m_pbuttonTrainMission5->SetChecked(true);
				break;
			case Training::c_TM_6_Practice_Arena:
				m_pbuttonTrainMission6->SetChecked(true);
				break;
				//TheBored 06-JUL-07: nanite mission
			case Training::c_TM_8_Nanite:
				m_pbuttonTrainMission8->SetChecked(true);
				break;
				//End TB
			default:
				break;
		}
	}

    //////////////////////////////////////////////////////////////////////////////
    //
    // UI Events
    //
    //////////////////////////////////////////////////////////////////////////////

    bool OnEvent(IItemEvent::Source *pevent, ItemID pitem)
    {
        return true;
    }

    bool OnButtonTrain()
    {
        LaunchMission();
        if (static_cast<int> (g_pnumberMissionNumber->GetValue ()) == Training::c_TM_10_Free_Flight)
        {
            //Skip slideshow -- Let stuff load before changing it
            TRef<IMessageBox>   pMsgBox = CreateMessageBox("Training simulation initiated...", NULL, false);
            GetWindow()->GetPopupContainer()->OpenPopup(pMsgBox, false);
            AddEventTarget(&TrainingScreen::OnFreeFlightSwitchOut, GetWindow(), 0.1f);
        }
        return true;
    }

    bool OnFreeFlightSwitchOut(void)
    {
        GetWindow()->StartTraining(Training::c_TM_10_Free_Flight);
        return false;
    }

	bool OnButtonMission(const int iMission)
	{
		g_pnumberMissionNumber->SetValue(iMission);
		CheckButton(iMission);
		m_pbuttonTrain->SetEnabled(true);
		m_pbuttonTrain->SetChecked(true);
		return true;
	}

    bool OnButtonTrainMission1()
    {
		return OnButtonMission(Training::c_TM_1_Introduction);
    }

    bool OnButtonTrainMission2()
    {
		return OnButtonMission(Training::c_TM_2_Basic_Flight);
    }

    bool OnButtonTrainMission3()
    {
		return OnButtonMission(Training::c_TM_3_Basic_Weaponry);
    }

    bool OnButtonTrainMission4()
    {
		return OnButtonMission(Training::c_TM_4_Enemy_Engagement);
    }

    bool OnButtonTrainMission5()
    {
		return OnButtonMission(Training::c_TM_5_Command_View);
    }

    bool OnButtonTrainMission6()
    {
		return OnButtonMission(Training::c_TM_6_Practice_Arena);
    }

	//TheBored 06-JUL-07: #8 added
	bool OnButtonTrainMission8()
    {
		return OnButtonMission(Training::c_TM_8_Nanite);
    }
	//End TB

    //////////////////////////////////////////////////////////////////////////////
    //
    // Screen Methods
    //
    //////////////////////////////////////////////////////////////////////////////

    Pane* GetPane()
    {
        return m_ppane;
    }

    //////////////////////////////////////////////////////////////////////////////
};

//////////////////////////////////////////////////////////////////////////////
//
// static initializer
//
//////////////////////////////////////////////////////////////////////////////
int             TrainingScreenBase::m_iMissionNext = Training::c_TM_1_Introduction;

//////////////////////////////////////////////////////////////////////////////
//
// The same list while the player uses the new screens. Its layout is
// Artwork/global/training.lua.
//
//////////////////////////////////////////////////////////////////////////////

namespace {
    struct Lesson {
        int         mission;
        const char* szName;
        const char* szText;
    };

    // in the order of the list; missions 7 and 9 don't exist any more
    const Lesson c_lessons[] = {
        { Training::c_TM_1_Introduction,     "Introduction",             "Introduction to Helium Run and the hangar." },
        { Training::c_TM_2_Basic_Flight,     "Basic flight",             "Learn the basics of spaceflight." },
        { Training::c_TM_3_Basic_Weaponry,   "Basic weaponry",           "Learn how to use the weapon and targeting systems." },
        { Training::c_TM_4_Enemy_Engagement, "Enemy engagement",         "Learn about intersector travel and economics." },
        { Training::c_TM_5_Command_View,     "Command view",             "Train to become a mission commander." },
        { Training::c_TM_6_Practice_Arena,   "Practice arena",           "Practice your combat skills in a simulated arena." },
        { Training::c_TM_8_Nanite,           "Support role 1 (nanning)", "Learn how to repair ships and stations." },
    };
}

const char* GetTrainingName(int iMission)
{
    for (const Lesson& lesson : c_lessons) {
        if (lesson.mission == iMission)
            return lesson.szName;
    }
    return "Training";
}

class NewTrainingScreen : public TrainingScreenBase
{
private:
    TRef<Image>     m_pimage;       // as large as the window
    ScriptNumber    m_pnumberChosen;
    std::vector<TRef<SimpleModifiableValue<bool>>> m_chosen; // the same for each row
    std::string     m_strAction;    // what was clicked. It waits for the next frame, because it takes this screen away.

    void Choose(size_t index)
    {
        g_pnumberMissionNumber->SetValue(c_lessons[index].mission);
        SetNumber(m_pnumberChosen, (float)index);
        for (size_t i = 0; i < m_chosen.size(); ++i)
            SetIfChanged<bool>(m_chosen[i], i == index);
    }

    bool Draw(Modeler* pmodeler, UiEngine& uiEngine)
    {
        const char* szScript = "global/training.lua";
        const auto fnAction = [this](const char* szAction) {
            return [this, szAction]() {
                m_strAction = szAction;
                return true;
            };
        };

        ScriptValues values;
        TRef<ContainerList> plist = new ContainerList({});
        m_pnumberChosen = MakeNumber(values, "Chosen");
        size_t chosen = 0;
        for (size_t i = 0; i < std::size(c_lessons); ++i) {
            const Lesson& lesson = c_lessons[i];
            if (lesson.mission == m_iMissionNext)
                chosen = i;
            m_chosen.push_back(new SimpleModifiableValue<bool>(false));

            ScriptValues row;
            row["Index"] = Plain((int)i);
            row["Name"] = Plain(std::string(lesson.szName));
            row["Text"] = Plain(std::string(lesson.szText));
            row["Chosen"] = Expose<bool>(m_chosen.back());
            row["Click"] = TypeExposer<TRef<IEventSink>>::Create(new CallbackSink([this, i]() {
                Choose(i);
                return true;
            }));
            row["Double click"] = TypeExposer<TRef<IEventSink>>::Create(new CallbackSink([this, i]() {
                Choose(i);
                m_strAction = "launch";
                return true;
            }));
            plist->InsertAtEnd(new UiObjectContainer(row));

            const std::string strIndex = std::to_string(i);
            values["Name " + strIndex] = Plain(std::string(lesson.szName));
            values["Text " + strIndex] = Plain(std::string(lesson.szText));
            TRef<Image> ppicture = pmodeler->LoadImage("trainingmission" + ZString(lesson.mission) + "bmp", false, false);
            values["Picture " + strIndex] = TypeExposer<TRef<Image>>::Create(ppicture ? (Image*)ppicture : Image::GetEmpty());
        }
        values["Lessons"] = TypeExposer<TRef<ContainerList>>::Create(plist);
        values["Lesson count"] = Plain((int)std::size(c_lessons));
        Choose(chosen);

        m_pimage = uiEngine.LoadImageFromLua(UiScreenConfiguration::Create(szScript, {
            { "launch", fnAction("launch") },
            { "back", fnAction("back") },
        }, values));
        m_pimage->Update();
        if (m_pimage->GetBounds().GetRect().IsEmpty()) {
            debugf("Training: %s failed, see lua.log. The old one shows.\n", szScript);
            return false;
        }
        return true;
    }

public:
    // null if the script failed
    static TRef<Screen> Create(Modeler* pmodeler, UiEngine& uiEngine)
    {
        g_pnumberMissionNumber = new ModifiableNumber(m_iMissionNext);
        TRef<NewTrainingScreen> pscreen = new NewTrainingScreen();
        return pscreen->Draw(pmodeler, uiEngine) ? (Screen*)pscreen : NULL;
    }

    Image* GetImage() override { return m_pimage; }

    void OnFrame() override
    {
        std::string strAction;
        strAction.swap(m_strAction);
        // the last thing in here, because the next screen takes this one away at once
        if (strAction == "launch")
            LaunchMission();
        else if (strAction == "back")
            OnButtonBack();
    }
};

//////////////////////////////////////////////////////////////////////////////
//
// Constructor
//
//////////////////////////////////////////////////////////////////////////////

TRef<Screen> CreateTrainingScreen(Modeler* pmodeler, UiEngine* puiEngine)
{
    // the option that starts training right away stays with the classic screen, which has it in its constructor
    if (puiEngine && !bStartTraining) {
        if (TRef<Screen> pscreen = NewTrainingScreen::Create(pmodeler, *puiEngine))
            return pscreen;
    }
    return new TrainingScreen(pmodeler);
}
