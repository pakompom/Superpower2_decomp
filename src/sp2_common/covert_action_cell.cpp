#include "golem_pch.hpp"

namespace SP2
{
UINT32 GCovertActionCell::m_iNextId = 0;

GCovertActionCell::GCovertActionCell()
{
    m_fTraining = 0.0f;
    m_eTargetUnitCategory = EUnitCategory::Undefined;
    m_iId = 0;
    m_iOwnerID = 0;
    m_iCountryToFrame = 0;
    m_iAssignedCountry = 0;
    m_iNextAssignedCountry = 0;
    m_eMissionType = ECovertActionsMissionType::Undefined;
    m_eTargetSector = ECovertActionsTargetSector::Undefined;
    m_eMissionComplexity = ECovertActionsMissionComplexity::Undefined;
    m_bDirty = true;
    m_ePreviousState = ECovertActionsCellState::Undefined;
}

GCovertActionCell::GCovertActionCell(const GCovertActionCell& in_Original)
{
    *this = in_Original;
}

GCovertActionCell::~GCovertActionCell()
{
}

bool GCovertActionCell::operator==(const GCovertActionCell& in_Other) const
{
    if(in_Other.m_iId == m_iId)
        return true;
    else
        return false;
}

GCovertActionCell& GCovertActionCell::operator=(const GCovertActionCell& in_Original)
{
    m_eTargetUnitCategory = in_Original.m_eTargetUnitCategory;
    m_iId = in_Original.m_iId;
    m_iOwnerID = in_Original.m_iOwnerID;
    m_fTraining = in_Original.m_fTraining;
    m_iCountryToFrame = in_Original.m_iCountryToFrame;
    m_iAssignedCountry = in_Original.m_iAssignedCountry;
    m_iNextAssignedCountry = in_Original.m_iNextAssignedCountry;
    m_eMissionType = in_Original.m_eMissionType;
    m_eTargetSector = in_Original.m_eTargetSector;
    m_bDirty = in_Original.m_bDirty;
    m_sName = in_Original.m_sName;
    m_iNameID = in_Original.m_iNameID;
    m_eMissionComplexity = in_Original.m_eMissionComplexity;
    m_vSubsequentStates = in_Original.m_vSubsequentStates;
    m_ePreviousState = in_Original.m_ePreviousState;

    m_StateInCreation = in_Original.m_StateInCreation;
    m_StateDormant = in_Original.m_StateDormant;
    m_StateActive = in_Original.m_StateActive;
    m_StateTraining = in_Original.m_StateTraining;
    m_StateGettingReady = in_Original.m_StateGettingReady;
    m_StateInTransit = in_Original.m_StateInTransit;
    m_StatePreparingMission = in_Original.m_StatePreparingMission;
    m_StateReadyToExecute = in_Original.m_StateReadyToExecute;

    m_iActualState = in_Original.m_iActualState;
    RegisterState(&m_StateInCreation, ECovertActionsCellState::InCreation);
    RegisterState(&m_StateDormant, ECovertActionsCellState::Dormant);
    RegisterState(&m_StateGettingReady, ECovertActionsCellState::GettingReady);
    RegisterState(&m_StateActive, ECovertActionsCellState::Active);
    RegisterState(&m_StateTraining, ECovertActionsCellState::Training);
    RegisterState(&m_StateInTransit, ECovertActionsCellState::InTransit);
    RegisterState(&m_StatePreparingMission, ECovertActionsCellState::PreparingMission);
    RegisterState(&m_StateReadyToExecute, ECovertActionsCellState::ReadyToExecute);
    m_pActualStateCachedPtr = m_mapStates[m_iActualState];
    return *this;
}

void GCovertActionCell::Initialize(ECovertActionsCellState::Enum in_eInitialState)
{
    RegisterState(&m_StateInCreation, ECovertActionsCellState::InCreation);
    RegisterState(&m_StateDormant, ECovertActionsCellState::Dormant);
    RegisterState(&m_StateGettingReady, ECovertActionsCellState::GettingReady);
    RegisterState(&m_StateActive, ECovertActionsCellState::Active);
    RegisterState(&m_StateTraining, ECovertActionsCellState::Training);
    RegisterState(&m_StateInTransit, ECovertActionsCellState::InTransit);
    RegisterState(&m_StatePreparingMission, ECovertActionsCellState::PreparingMission);
    RegisterState(&m_StateReadyToExecute, ECovertActionsCellState::ReadyToExecute);
    if(ChangeState(in_eInitialState))
        m_bDirty = true;
}

bool GCovertActionCell::Dirty() const
{
    return m_bDirty;
}

void GCovertActionCell::Dirty(bool in_bDirty)
{
    m_bDirty = in_bDirty;
}

void GCovertActionCell::ID(UINT32 in_iId)
{
    m_iId = in_iId;
}

UINT32 GCovertActionCell::ID() const
{
    return m_iId;
}

void GCovertActionCell::OwnerID(UINT32 in_iOwnerID)
{
    m_iOwnerID = in_iOwnerID;
}

UINT32 GCovertActionCell::OwnerID() const
{
    return m_iOwnerID;
}

void GCovertActionCell::UnitCategory(EUnitCategory::Enum in_UnitCategory)
{
    m_eTargetUnitCategory = in_UnitCategory;
}

SP2::EUnitCategory::Enum GCovertActionCell::UnitCategory() const
{
    return m_eTargetUnitCategory;
}

void GCovertActionCell::ResourceType(EResources::Enum in_ResourceType)
{
    m_eTargetRessource = in_ResourceType;
}

SP2::EResources::Enum GCovertActionCell::ResourceType() const
{
    return m_eTargetRessource;
}

void GCovertActionCell::CountryToFrame(UINT32 in_iCountryToFrame)
{
    m_iCountryToFrame = in_iCountryToFrame;
}

UINT32 GCovertActionCell::CountryToFrame() const
{
    return m_iCountryToFrame;
}

void GCovertActionCell::AssignedCountry(UINT32 in_iAssignedCountry)
{
    gassert(in_iAssignedCountry > 0, "Assigned country of covert action cells should be higher than 0");
    m_iAssignedCountry = in_iAssignedCountry;
}

UINT32 GCovertActionCell::AssignedCountry() const
{
    return m_iAssignedCountry;
}

void GCovertActionCell::ExperienceLevel(REAL32 in_fExperienceLevel)
{
    m_fTraining = in_fExperienceLevel;
}

REAL32 GCovertActionCell::ExperienceLevel() const
{
    return m_fTraining;
}

ECovertActionCellTraining::Enum GCovertActionCell::ExperienceLevelType() const
{
    using namespace ECovertActionCellTraining;
    Enum l_eLevel = Unknown;
    if(m_fTraining >= Recruit && m_fTraining < Regular)
        l_eLevel = Recruit;
    else if(m_fTraining >= Regular && m_fTraining < Veteran)
        l_eLevel = Regular;
    else if(m_fTraining >= Veteran && m_fTraining < Elite)
        l_eLevel = Veteran;
    else if(m_fTraining >= Elite)
        l_eLevel = Elite;
    gassert(l_eLevel != Unknown, "GCovertActionCell::ExperienceLevelType Unhandled training type");
    return l_eLevel;
}

ECovertActionCellTraining::Enum GCovertActionCell::NextExperienceLevelType() const
{
    using namespace ECovertActionCellTraining;
    Enum l_eNextLevel = Unknown;
    switch(ExperienceLevelType())
    {
    case Recruit:
        l_eNextLevel = Regular;
        break;
    case Regular:
        l_eNextLevel = Veteran;
        break;
    case Veteran:
        l_eNextLevel = Elite;
        break;
    }
    return l_eNextLevel;
}

REAL64 GCovertActionCell::UpkeepFee() const
{
    REAL64 l_fUpkeep = c_fCovertActionsBaseUpkeepFee;
    if(ActualState() == ECovertActionsCellState::Dormant)
        l_fUpkeep *= c_fCovertActionsCellsDormant;

    switch(ExperienceLevelType())
    {
    case ECovertActionCellTraining::Recruit:
        l_fUpkeep *= c_fCovertActionsCellsRecruit;
        break;
    case ECovertActionCellTraining::Regular:
        l_fUpkeep *= c_fCovertActionsCellsRegular;
        break;
    case ECovertActionCellTraining::Veteran:
        l_fUpkeep *= c_fCovertActionsCellsVeteran;
        break;
    case ECovertActionCellTraining::Elite:
        l_fUpkeep *= c_fCovertActionsCellsElite;
        break;
    default:
        gassert(false, "GWorldBehavior::Iterate_Budget_Expense_Security(): No training level");
        break;
    }
    return l_fUpkeep;
}

GString GCovertActionCell::Name() const
{
    return m_sName;
}

void GCovertActionCell::Name(const GString& in_sName)
{
    m_sName = in_sName;
}

void GCovertActionCell::NameID(INT32 in_iNameID)
{
    m_iNameID = in_iNameID;
}

INT32 GCovertActionCell::NameID() const
{
    return m_iNameID;
}

void GCovertActionCell::MissionType(ECovertActionsMissionType::Enum in_MissionType)
{
    m_eMissionType = in_MissionType;
}

ECovertActionsMissionType::Enum GCovertActionCell::MissionType() const
{
    return m_eMissionType;
}

void GCovertActionCell::TargetSector(ECovertActionsTargetSector::Enum in_TargetSector)
{
    m_eTargetSector = in_TargetSector;
}

ECovertActionsTargetSector::Enum GCovertActionCell::TargetSector() const
{
    return m_eTargetSector;
}

void GCovertActionCell::MissionComplexity(ECovertActionsMissionComplexity::Enum in_MissionComplexity)
{
    m_eMissionComplexity = in_MissionComplexity;
}

ECovertActionsMissionComplexity::Enum GCovertActionCell::MissionComplexity() const
{
    return m_eMissionComplexity;
}

void GCovertActionCell::NextAssignedCountry(UINT32 in_iCountryId)
{
    gassert(in_iCountryId > 0, "Assigned country of covert action cells should be higher than 0");
    m_iNextAssignedCountry = in_iCountryId;
}

UINT32 GCovertActionCell::NextAssignedCountry() const
{
    return m_iNextAssignedCountry;
}

void GCovertActionCell::CancelAction()
{
    using namespace ECovertActionsCellState;
    Enum l_eNextState = Undefined;
    switch(m_iActualState)
    {
    case GettingReady:
        m_StateGettingReady.m_bCancel = true;
        l_eNextState = Dormant;
        break;
    case InTransit:
        m_StateInTransit.m_bCancel = true;
        l_eNextState = m_ePreviousState;
        break;
    case PreparingMission:
        m_StatePreparingMission.m_bCancel = true;
        l_eNextState = Active;
        break;
    case ReadyToExecute:
        m_StateReadyToExecute.m_bCancel = true;
        l_eNextState = Active;
        break;
    case Training:
        m_StateTraining.m_bCancel = true;
        l_eNextState = Active;
        break;
    default:
        return;
    }

    gassert(l_eNextState != Undefined, "GCovertActionCell::CancelAction Invalid next state to transit to ");
    const bool l_bChanged = ChangeState(l_eNextState);
    gassert(l_bChanged, "GCovertActionCell::CancelAction Change state failed in cancel, incoherence");
}

REAL32 GCovertActionCell::Progression() const
{
    using namespace ECovertActionsCellState;
    REAL64 l_fTimeBeginning = 0.0;
    REAL64 l_fTimeDelay = 0.0;
    switch(ActualState())
    {
    case InCreation:
        l_fTimeBeginning = m_StateInCreation.m_fCreationTimeBeginning;
        l_fTimeDelay = m_StateInCreation.m_fTimeToCreate;
        break;
    case GettingReady:
        l_fTimeBeginning = m_StateGettingReady.m_fTimeBeginning;
        l_fTimeDelay = c_fCovertActionsCellGettingReadyTimeDays;
        break;
    case Training:
        l_fTimeBeginning = m_StateTraining.m_fTimeBeginning;
        l_fTimeDelay = m_StateTraining.m_fTimeToTrain;
        break;
    case InTransit:
        l_fTimeBeginning = m_StateInTransit.m_fTimeBeginning;
        l_fTimeDelay = c_fCovertActionsCellInTransitDays;
        break;
    case PreparingMission:
        l_fTimeBeginning = m_StatePreparingMission.m_fTimeBeginning;
        l_fTimeDelay = c_fCovertActoinsCellPreparingMissionDays;
        break;
    case Dormant:
    case Active:
    case ReadyToExecute:
        return 1.0f;
    default:
        gassert(false, "GCovertActionCell::Progression() Invalid state");
        break;
    }
    return static_cast<REAL32>((g_Joshua.GameTime() - l_fTimeBeginning) / l_fTimeDelay);
}

const vector<ECovertActionsCellState::Enum>& GCovertActionCell::SubsequentStates() const
{
    return m_vSubsequentStates;
}

void GCovertActionCell::SubsequentStateAdd(ECovertActionsCellState::Enum in_eSubsequentState)
{
    m_vSubsequentStates.push_back(in_eSubsequentState);
}

ECovertActionsCellState::Enum GCovertActionCell::SubsequentStatePop()
{
    gassert(m_vSubsequentStates.size(), "User should make sure there are items in the list before calling pop");
    const ECovertActionsCellState::Enum l_eState = m_vSubsequentStates[0];
    m_vSubsequentStates.erase(m_vSubsequentStates.begin());
    return l_eState;
}

bool GCovertActionCell::Serialize(GIBuffer& out_Buffer) const
{
    out_Buffer << m_iId << m_sName << m_iNameID << m_fTraining << m_vSubsequentStates
               << static_cast<UINT8>(m_iOwnerID)
               << static_cast<UINT8>(m_iCountryToFrame)
               << static_cast<UINT8>(m_iAssignedCountry)
               << static_cast<UINT8>(m_iNextAssignedCountry)
               << static_cast<UINT8>(m_eMissionType)
               << static_cast<UINT8>(m_eTargetUnitCategory)
               << static_cast<UINT8>(m_eTargetSector)
               << static_cast<UINT8>(m_eMissionComplexity)
               << static_cast<UINT8>(m_ePreviousState)
               << m_iActualState;

    m_StateInCreation.Serialize(out_Buffer);
    m_StateDormant.Serialize(out_Buffer);
    m_StateGettingReady.Serialize(out_Buffer);
    m_StateActive.Serialize(out_Buffer);
    m_StateTraining.Serialize(out_Buffer);
    m_StateInTransit.Serialize(out_Buffer);
    m_StatePreparingMission.Serialize(out_Buffer);
    m_StateReadyToExecute.Serialize(out_Buffer);
    m_bDirty = false;
    return true;
}

bool GCovertActionCell::Unserialize(GOBuffer& in_Buffer)
{
    in_Buffer >> m_iId >> m_sName >> m_iNameID >> m_fTraining >> m_vSubsequentStates;
    UINT8 l_iOwnerID;
    UINT8 l_iCountryToFrame;
    UINT8 l_iAssignedCountry;
    UINT8 l_iNextAssignedCountry;
    in_Buffer >> l_iOwnerID >> l_iCountryToFrame >> l_iAssignedCountry >> l_iNextAssignedCountry;
    m_iOwnerID = l_iOwnerID;
    m_iCountryToFrame = l_iCountryToFrame;
    m_iAssignedCountry = l_iAssignedCountry;
    m_iNextAssignedCountry = l_iNextAssignedCountry;

    UINT8 l_iMissionType;
    UINT8 l_iTarget;
    UINT8 l_iTargetSector;
    UINT8 l_iMissionComplexity;
    UINT8 l_iPreviousState;
    INT32 l_iActualState;
    in_Buffer >> l_iMissionType >> l_iTarget >> l_iTargetSector >> l_iMissionComplexity
              >> l_iPreviousState >> l_iActualState;
    m_eMissionType = static_cast<ECovertActionsMissionType::Enum>(l_iMissionType);
    m_eTargetUnitCategory = static_cast<EUnitCategory::Enum>(l_iTarget);
    m_eTargetSector = static_cast<ECovertActionsTargetSector::Enum>(l_iTargetSector);
    m_eMissionComplexity = static_cast<ECovertActionsMissionComplexity::Enum>(l_iMissionComplexity);
    m_ePreviousState = static_cast<ECovertActionsCellState::Enum>(l_iPreviousState);

    m_StateInCreation.Unserialize(in_Buffer);
    m_StateDormant.Unserialize(in_Buffer);
    m_StateGettingReady.Unserialize(in_Buffer);
    m_StateActive.Unserialize(in_Buffer);
    m_StateTraining.Unserialize(in_Buffer);
    m_StateInTransit.Unserialize(in_Buffer);
    m_StatePreparingMission.Unserialize(in_Buffer);
    m_StateReadyToExecute.Unserialize(in_Buffer);

    RegisterState(&m_StateInCreation, ECovertActionsCellState::InCreation);
    RegisterState(&m_StateDormant, ECovertActionsCellState::Dormant);
    RegisterState(&m_StateGettingReady, ECovertActionsCellState::GettingReady);
    RegisterState(&m_StateActive, ECovertActionsCellState::Active);
    RegisterState(&m_StateTraining, ECovertActionsCellState::Training);
    RegisterState(&m_StateInTransit, ECovertActionsCellState::InTransit);
    RegisterState(&m_StatePreparingMission, ECovertActionsCellState::PreparingMission);
    RegisterState(&m_StateReadyToExecute, ECovertActionsCellState::ReadyToExecute);
    m_iActualState = l_iActualState;
    m_pActualStateCachedPtr = m_mapStates[m_iActualState];
    return true;
}

GStateInCreation::GStateInCreation()
{
    m_fCreationTimeBeginning = 0.0;
    m_fTimeToCreate = 0.0;
}

GStateGettingReady::GStateGettingReady()
{
    m_fTimeBeginning = 0.0;
    m_bCancel = false;
}

GStateInTransit::GStateInTransit()
{
    m_fTimeBeginning = 0.0;
    m_bCancel = false;
}

GStatePreparingMission::GStatePreparingMission()
{
    m_fTimeBeginning = 0.0;
    m_bCancel = false;
}

void GStateInTransit::OnIterate()
{
    GCovertActionCell* l_pCell = static_cast<GCovertActionCell*>(m_pMachine);
    gassert(l_pCell->m_iNextAssignedCountry != 0, "should not happen, next assigned country should be > 0");
    const REAL64 l_fEndTime = m_fTimeBeginning + c_fCovertActionsCellInTransitDays;
    if(g_Joshua.GameTime() > l_fEndTime)
    {
        gassert(l_pCell->m_iNextAssignedCountry <= GDALInterface::Instance->NbCountry(),
                "GStateInTransit::OnIterate invalid next country to be assigned to");
        l_pCell->m_iAssignedCountry = l_pCell->m_iNextAssignedCountry;
        gassert(l_pCell->m_iAssignedCountry, "Assigned country of covert action cells should be higher than 0");
        l_pCell->m_iNextAssignedCountry = 0;
        gassert(l_pCell->m_ePreviousState == ECovertActionsCellState::Active ||
                l_pCell->m_ePreviousState == ECovertActionsCellState::Dormant,
                "Cell was in transit, but not previously active or dormant");
        m_pMachine->ChangeState(l_pCell->m_ePreviousState);
    }
}

void GStateReadyToExecute::OnEnter()
{
    GCovertActionCell* l_pCell = static_cast<GCovertActionCell*>(m_pMachine);
    l_pCell->Dirty(true);
    m_bCancel = false;
}

GStateTraining::GStateTraining()
{
    m_fTimeBeginning = 0.0;
    m_fTimeToTrain = 0.0;
    m_bCancel = false;
}

void GStateTraining::OnIterate()
{
    GCovertActionCell* l_pCell = static_cast<GCovertActionCell*>(m_pMachine);
    const REAL64 l_fEndTime = m_fTimeToTrain + m_fTimeBeginning;
    if(g_Joshua.GameTime() > l_fEndTime)
    {
        l_pCell->m_fTraining += 1.0f;
        m_pMachine->ChangeState(ECovertActionsCellState::Active);
        l_pCell->m_fTraining = (REAL32)l_pCell->NextExperienceLevelType();
    }
}

void GStateTraining::OnEnter()
{
    GCovertActionCell* l_pCell = static_cast<GCovertActionCell*>(m_pMachine);
    l_pCell->Dirty(true);
    m_fTimeBeginning = g_Joshua.GameTime();
    m_bCancel = false;

    const ECovertActionCellTraining::Enum l_eNextLevel = l_pCell->NextExperienceLevelType();
    const ECovertActionCellTraining::Enum l_eCurrentLevel = l_pCell->ExperienceLevelType();
    if(l_eNextLevel == ECovertActionCellTraining::Unknown)
        m_fTimeToTrain = 0.0;
    else
    {
        const REAL32 l_fProgress = (l_pCell->ExperienceLevel() - l_eCurrentLevel) / (l_eNextLevel - l_eCurrentLevel);
        gassert(l_fProgress >= 0.f && l_fProgress <= 1.f, "GStateTraining::OnEnter Should be between 0 and 1");
        switch(l_eNextLevel)
        {
        case ECovertActionCellTraining::Regular:
            m_fTimeToTrain = c_fCovertActionsCellTrainingOneLevelDays;
            break;
        case ECovertActionCellTraining::Veteran:
            m_fTimeToTrain = c_fCovertActionsCellTrainingOneLevelDays * 2;
            break;
        case ECovertActionCellTraining::Elite:
            m_fTimeToTrain = c_fCovertActionsCellTrainingOneLevelDays * 4;
            break;
        default:
            gassert(false, "GStateTraining::OnEnter incoherence");
        }
        m_fTimeToTrain = (1.0 - l_fProgress) * m_fTimeToTrain;
    }
}

void GStateActive::OnIterate()
{
    GCovertActionCell* l_pCell = static_cast<GCovertActionCell*>(m_pMachine);
    if(l_pCell->SubsequentStates().size())
    {
        const ECovertActionsCellState::Enum l_eNextState = l_pCell->SubsequentStatePop();
        m_pMachine->ChangeState(l_eNextState);
    }
}

void GStateInCreation::OnIterate()
{
    GCovertActionCell* l_pCell = static_cast<GCovertActionCell*>(m_pMachine);
    l_pCell->Dirty(true);
    const REAL64 l_fEndTime = m_fTimeToCreate + m_fCreationTimeBeginning;
    if(g_Joshua.GameTime() > l_fEndTime)
        m_pMachine->ChangeState(ECovertActionsCellState::Dormant);
}

void GStateInCreation::OnEnter()
{
    m_fCreationTimeBeginning = g_Joshua.GameTime();
    GCovertActionCell* l_pCell = static_cast<GCovertActionCell*>(m_pMachine);
    l_pCell->Dirty(true);

    const ECovertActionCellTraining::Enum l_eLevel = l_pCell->ExperienceLevelType();
    m_fTimeToCreate = c_fCovertActionCellCreationTimeDays;
    switch(l_eLevel)
    {
    case ECovertActionCellTraining::Recruit:
        break;
    case ECovertActionCellTraining::Regular:
        m_fTimeToCreate = 180.0;
        break;
    case ECovertActionCellTraining::Veteran:
        m_fTimeToCreate = 360.0;
        break;
    case ECovertActionCellTraining::Elite:
        m_fTimeToCreate = 420.0;
        break;
    default:
        gassert(false, "GStateInCreation::OnEnter Unhandled training type");
    }
}

void GStateInCreation::OnExit()
{
    m_fCreationTimeBeginning = -1.0;
    static_cast<GCovertActionCell*>(m_pMachine)->m_ePreviousState = ECovertActionsCellState::InCreation;
}

bool GStateInCreation::CanTransitTo(INT32 in_iNewState)
{
    if(in_iNewState == ECovertActionsCellState::Dormant)
        return true;
    return false;
}

bool GStateInCreation::Serialize(GIBuffer& out_Buffer) const
{
    out_Buffer << m_fCreationTimeBeginning << m_fTimeToCreate;
    return true;
}

bool GStateInCreation::Unserialize(GOBuffer& in_Buffer)
{
    in_Buffer >> m_fCreationTimeBeginning >> m_fTimeToCreate;
    return true;
}

void GStateDormant::OnEnter()
{
    static_cast<GCovertActionCell*>(m_pMachine)->Dirty(true);
}

void GStateDormant::OnExit()
{
    static_cast<GCovertActionCell*>(m_pMachine)->m_ePreviousState = ECovertActionsCellState::Dormant;
}

void GStateDormant::OnIterate()
{
}

bool GStateDormant::CanTransitTo(INT32 in_iNewState)
{
    if(in_iNewState == ECovertActionsCellState::GettingReady ||
       in_iNewState == ECovertActionsCellState::InTransit)
        return true;
    return false;
}

bool GStateDormant::Serialize(GIBuffer&) const
{
    return true;
}

bool GStateDormant::Unserialize(GOBuffer&)
{
    return true;
}

void GStateGettingReady::OnEnter()
{
    static_cast<GCovertActionCell*>(m_pMachine)->Dirty(true);
    m_fTimeBeginning = g_Joshua.GameTime();
    m_bCancel = false;
}

void GStateGettingReady::OnExit()
{
    m_fTimeBeginning = -1.0;
    static_cast<GCovertActionCell*>(m_pMachine)->m_ePreviousState = ECovertActionsCellState::GettingReady;
}

void GStateGettingReady::OnIterate()
{
    const REAL64 l_fEndTime = m_fTimeBeginning + c_fCovertActionsCellGettingReadyTimeDays;
    if(g_Joshua.GameTime() > l_fEndTime)
        m_pMachine->ChangeState(ECovertActionsCellState::Active);
}

bool GStateGettingReady::CanTransitTo(INT32 in_iNewState)
{
    switch(in_iNewState)
    {
    case ECovertActionsCellState::Dormant:
    case ECovertActionsCellState::Active:
        return true;
    default:
        return false;
    }
}

bool GStateGettingReady::Serialize(GIBuffer& out_Buffer) const
{
    out_Buffer << m_fTimeBeginning << m_bCancel;
    return true;
}

bool GStateGettingReady::Unserialize(GOBuffer& in_Buffer)
{
    in_Buffer >> m_fTimeBeginning >> m_bCancel;
    return true;
}

void GStateActive::OnEnter()
{
    static_cast<GCovertActionCell*>(m_pMachine)->Dirty(true);
}

void GStateActive::OnExit()
{
    static_cast<GCovertActionCell*>(m_pMachine)->m_ePreviousState = ECovertActionsCellState::Active;
}

bool GStateActive::CanTransitTo(INT32 in_iNewState)
{
    if(in_iNewState == ECovertActionsCellState::Dormant ||
       (in_iNewState > ECovertActionsCellState::Active &&
        in_iNewState <= ECovertActionsCellState::PreparingMission))
        return true;
    return false;
}

bool GStateActive::Serialize(GIBuffer&) const
{
    return true;
}

bool GStateActive::Unserialize(GOBuffer&)
{
    return true;
}

void GStateTraining::OnExit()
{
    m_fTimeBeginning = -1.0;
    static_cast<GCovertActionCell*>(m_pMachine)->m_ePreviousState = ECovertActionsCellState::Training;
}

bool GStateTraining::CanTransitTo(INT32 in_iNewState)
{
    if(in_iNewState == ECovertActionsCellState::Active)
        return true;
    return false;
}

bool GStateTraining::Serialize(GIBuffer& out_Buffer) const
{
    out_Buffer << m_fTimeBeginning << m_bCancel << m_fTimeToTrain;
    return true;
}

bool GStateTraining::Unserialize(GOBuffer& in_Buffer)
{
    in_Buffer >> m_fTimeBeginning >> m_bCancel >> m_fTimeToTrain;
    return true;
}

void GStateInTransit::OnEnter()
{
    static_cast<GCovertActionCell*>(m_pMachine)->Dirty(true);
    m_fTimeBeginning = g_Joshua.GameTime();
    m_bCancel = false;
}

void GStateInTransit::OnExit()
{
    m_fTimeBeginning = -1.0;
    static_cast<GCovertActionCell*>(m_pMachine)->m_ePreviousState = ECovertActionsCellState::InTransit;
}

bool GStateInTransit::CanTransitTo(INT32 in_iNewState)
{
    switch(in_iNewState)
    {
    case ECovertActionsCellState::Dormant:
    case ECovertActionsCellState::Active:
        return true;
    default:
        return false;
    }
}

bool GStateInTransit::Serialize(GIBuffer& out_Buffer) const
{
    out_Buffer << m_fTimeBeginning << m_bCancel;
    return true;
}

bool GStateInTransit::Unserialize(GOBuffer& in_Buffer)
{
    in_Buffer >> m_fTimeBeginning >> m_bCancel;
    return true;
}

void GStatePreparingMission::OnEnter()
{
    static_cast<GCovertActionCell*>(m_pMachine)->Dirty(true);
    m_fTimeBeginning = g_Joshua.GameTime();
    m_bCancel = false;
}

void GStatePreparingMission::OnExit()
{
    m_fTimeBeginning = -1.0;
    static_cast<GCovertActionCell*>(m_pMachine)->m_ePreviousState = ECovertActionsCellState::PreparingMission;
}

void GStatePreparingMission::OnIterate()
{
    const REAL64 l_fEndTime = m_fTimeBeginning + c_fCovertActoinsCellPreparingMissionDays;
    if(g_Joshua.GameTime() > l_fEndTime)
        m_pMachine->ChangeState(ECovertActionsCellState::ReadyToExecute);
}

bool GStatePreparingMission::CanTransitTo(INT32 in_iNewState)
{
    if(in_iNewState == ECovertActionsCellState::Active ||
       in_iNewState == ECovertActionsCellState::ReadyToExecute)
        return true;
    return false;
}

bool GStatePreparingMission::Serialize(GIBuffer& out_Buffer) const
{
    out_Buffer << m_fTimeBeginning << m_bCancel;
    return true;
}

bool GStatePreparingMission::Unserialize(GOBuffer& in_Buffer)
{
    in_Buffer >> m_fTimeBeginning >> m_bCancel;
    return true;
}

void GStateReadyToExecute::OnExit()
{
    static_cast<GCovertActionCell*>(m_pMachine)->m_ePreviousState = ECovertActionsCellState::ReadyToExecute;
}

void GStateReadyToExecute::OnIterate()
{
}

bool GStateReadyToExecute::CanTransitTo(INT32 in_iNewState)
{
    if(in_iNewState == ECovertActionsCellState::Active)
        return true;
    return false;
}

bool GStateReadyToExecute::Serialize(GIBuffer& out_Buffer) const
{
    out_Buffer << m_bCancel;
    return true;
}

bool GStateReadyToExecute::Unserialize(GOBuffer& in_Buffer)
{
    in_Buffer >> m_bCancel;
    return true;
}
}
