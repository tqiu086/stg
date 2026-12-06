#include "Tools/StgAssetTools.h"

#include "Engine/StaticMeshSocket.h"
#include "ContentStreaming.h"
#include "RenderingThread.h"
#if WITH_EDITOR
#include "AssetCompilingManager.h"
#include "ShaderCompiler.h"
#endif

void UStgAssetTools::SetStaticMeshSocketName(UStaticMeshSocket* Socket, FName NewName)
{
	if (Socket)
	{
		Socket->Modify();
		Socket->SocketName = NewName;
	}
}

void UStgAssetTools::FinishAllCompilation()
{
#if WITH_EDITOR
	FAssetCompilingManager::Get().FinishAllCompilation();
	if (GShaderCompilingManager)
	{
		GShaderCompilingManager->FinishAllCompilation();
	}
#endif
	// Load every pending texture/mesh mip, then let the render thread catch up.
	IStreamingManager::Get().StreamAllResources(10.f);
	FlushRenderingCommands();
}
