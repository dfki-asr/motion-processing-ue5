//Copyright (c) 2026 Jan Niklas Braun, Janis Sprenger, Jan Bohnert (German Research Center for Artificial Intelligence, DFKI)
//
// Distributed under the MIT License (MIT) (See accompanying file LICENSE.txt
// or copy at http://opensource.org/licenses/MIT)


#include "motion_processing_ue5.h"

#define LOCTEXT_NAMESPACE "Fmotion_processing_ue5Module"

void Fmotion_processing_ue5Module::StartupModule()
{
	// This code will execute after your module is loaded into memory; the exact timing is specified in the .uplugin file per-module
}

void Fmotion_processing_ue5Module::ShutdownModule()
{
	// This function may be called during shutdown to clean up your module.  For modules that support dynamic reloading,
	// we call this function before unloading the module.
}

#undef LOCTEXT_NAMESPACE
	
IMPLEMENT_MODULE(Fmotion_processing_ue5Module, motion_processing_ue5)