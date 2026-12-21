// Bradley Christensen - 2022-2026
#pragma once



//----------------------------------------------------------------------------------------------------------------------
// ADD NEW COMPONENT:
//
// Update:
//  1. Write constructor that takes an xml element
//  2. EntityDef header and constructor (EntityDef::EntityDef)
//	3. SEntityFactory::CreateEntityFromDef
//  4. Register component in Game.cpp



//----------------------------------------------------------------------------------------------------------------------
// Components
//
#include "CAbility.h"
#include "CAIController.h"
#include "CAnimation.h"
#include "CCollision.h"
#include "CDeath.h"
#include "CEnemy.h"
#include "CEntityName.h"
#include "CHealth.h"
#include "CLifetime.h"
#include "CMovement.h"
#include "CPlaceable.h"
#include "CProjectile.h"
#include "CPuddle.h"
#include "CRender.h"
#include "CTags.h"
#include "CTime.h"
#include "CTower.h"
#include "CTransform.h"



//----------------------------------------------------------------------------------------------------------------------
// Singletons
//
#include "AllSingletonComponents.h"
