//Copyright (c) 2026 Jan Niklas Braun, Janis Sprenger, Jan Bohnert (German Research Center for Artificial Intelligence, DFKI)
//
// Distributed under the MIT License (MIT) (See accompanying file LICENSE.txt
// or copy at http://opensource.org/licenses/MIT)


#pragma once

#include "CoreMinimal.h"
#include "Modules/ModuleManager.h"

class Fmotion_processing_ue5Module : public IModuleInterface
{
public:

	/** IModuleInterface implementation */
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;
};
