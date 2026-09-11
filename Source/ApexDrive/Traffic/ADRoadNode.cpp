// ADRoadNode.cpp - Implementation of AADRoadNode.
// Location: Source/ApexDrive/Traffic/ADRoadNode.cpp
#include "Traffic/ADRoadNode.h"

AADRoadNode::AADRoadNode()
{
	PrimaryActorTick.bCanEverTick = false;
}

FVector AADRoadNode::GetNodePosition() const
{
	return GetActorLocation();
}
