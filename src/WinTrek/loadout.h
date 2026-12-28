/*==========================================================================
 *
 *  Copyright (C) 1997,1998 Microsoft Corporation. All Rights Reserved.
 *
 *  File:  TrekCtrls.h
 *
 *  Author: 
 *
 ***************************************************************************/

#ifndef _LOADOUT_H
#define _LOADOUT_H

#include"trekmdl.h"

#include <vector>

/////////////////////////////////////////////////////////////////////////////
//
// The rules for investing. The old investments pane and the panel of the new
// hangar (investpanel.h) share them. A bucket is one of our side's items.
//
/////////////////////////////////////////////////////////////////////////////

const int c_cInvestmentGroups = 6;  // the tabs: construction, garrison, supremacy, tactical, expansion and shipyard

// In a waiting room, where everything is unlocked
bool IsNothingToResearch();

// Whether the list has it. The second one is about the item that comes before it, such as the first version of an upgrade
bool IsInvestmentListed(IbucketIGC* pbucket, bool bShowAll, bool bShowCompleted);
bool IsInvestmentReached(IbucketIGC* pbucket, bool bShowAll);

// Whether the game's settings allow that kind of base and research
bool IsInvestmentGroupAllowed(BuyableGroupID group);

// Whether a tab is lit
bool HasInvestments(BuyableGroupID group, bool bShowAll);

// What has to be built or researched first. Empty if it can be bought, and also if it is obsolete
std::vector<IbucketIGC*> GetInvestmentNeeds(IbucketIGC* pbucket);

// "Build Miner (2/4)", or only the name of something to research
ZString GetInvestmentName(IbucketIGC* pbucket);

// The whole price until someone pays a part, and then the rest
Money GetInvestmentPriceLeft(IbucketIGC* pbucket);

// "0m:40s", empty unless it is being built
ZString GetInvestmentTimeLeft(IbucketIGC* pbucket);

enum class BuilderStatus {
    None,       // nothing to say, or not a base
    Preparing,  // paid for
    EnRoute,
    Waiting,    // for orders
    NoRock,     // no place to build it
};
BuilderStatus GetBuilderStatus(IbucketIGC* pbucket);

// Miners and the like that we have as many of as the game allows
bool IsAtDroneMaximum(IbucketIGC* pbucket);

// The kind of rock a base needs, or 0
AsteroidAbilityBitMask GetInvestmentAsteroid(IbucketIGC* pbucket);

bool CanInvest(IbucketIGC* pbucket);

// How much Invest pays now: as much as it needs and we have, or a tenth of the price. A part never finishes it. 0 if it can't
Money GetInvestment(IbucketIGC* pbucket, bool bPart);
void Invest(IbucketIGC* pbucket, bool bPart);

/////////////////////////////////////////////////////////////////////////////
//
// PartInfoPane
//
/////////////////////////////////////////////////////////////////////////////

class ConnectorPane : public ValuePane 
{
public:
    static TRef<ConnectorPane> Create();
    virtual void SetVisible(bool bVisible) = 0;
};

class PartInfoPane : public ValuePane 
{
public:
    static TRef<PartInfoPane> Create(ConnectorPane* pConnectorPanePurchases, ConnectorPane* pConnectorPaneInventory);

    virtual void DisplayTeamPurchase(IbucketIGC* pBucket, bool bPartInInventory) = 0;
    virtual void DisplayNothing() = 0;
};

/////////////////////////////////////////////////////////////////////////////
//
// PurchasesPane
//
/////////////////////////////////////////////////////////////////////////////

class PurchasesPane : public ValuePane 
{
public:
    static TRef<PurchasesPane> Create(PartInfoPane* pPartInfoPane);
    virtual  void SetPaneWindow(Window* pWindow) = 0;
};


#endif

