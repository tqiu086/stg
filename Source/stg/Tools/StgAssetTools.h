// Small helpers for tools/import_to_unreal.py where the engine exposes no script API.
#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "StgAssetTools.generated.h"

class UStaticMeshSocket;

UCLASS()
class STG_API UStgAssetTools : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * Rename a static mesh socket. The FBX importer strips the "SOCKET_" prefix from socket
	 * empties; the import script uses this to restore names like SOCKET_Core (see CLAUDE.md).
	 * SocketName is read-only to scripts, hence this function.
	 */
	UFUNCTION(BlueprintCallable, Category = "Stg|Assets")
	static void SetStaticMeshSocketName(UStaticMeshSocket* Socket, FName NewName);

	/** Block until async asset (textures, meshes) and shader compilation is done (editor), all
	 *  streaming requests are served, and the render thread is flushed, so a scripted capture shows
	 *  final materials. The editor exits when -ExecutePythonScript returns, so it cannot just tick. */
	UFUNCTION(BlueprintCallable, Category = "Stg|Assets")
	static void FinishAllCompilation();
};
