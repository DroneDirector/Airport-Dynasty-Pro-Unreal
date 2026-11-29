// The engine's own motion for the frame generation (to-do 387, owner 2026-11-29: work the way NVIDIA's and AMD's
// frame generation do - the engine already knows how every pixel moved, from what it computes for its anti-aliasing).
// Once a frame, just before post-processing, a small pass (Shaders/Private/FrameGenMotion.usf) turns the velocity
// buffer and the depth into "where was this pixel in the frame before" for the whole screen; the picture is handed to
// the display chain (FrameGen.cpp) in the order the frames are shown, with a note when the camera cut.
#include "FrameGenSwapChain.h"
#include "SceneViewExtension.h"
#include "SceneView.h"
#include "GlobalShader.h"
#include "ShaderParameterStruct.h"
#include "RenderGraphBuilder.h"
#include "RenderGraphUtils.h"
#include "RenderTargetPool.h"
#include "SceneTexturesConfig.h"
#include "FXRenderingUtils.h"
#include "PostProcess/PostProcessInputs.h"
#include "Misc/ScopeLock.h"

class FADPFrameGenMotionCS : public FGlobalShader
{
public:
	DECLARE_GLOBAL_SHADER(FADPFrameGenMotionCS);
	SHADER_USE_PARAMETER_STRUCT(FADPFrameGenMotionCS, FGlobalShader);
	BEGIN_SHADER_PARAMETER_STRUCT(FParameters, )
		SHADER_PARAMETER_RDG_TEXTURE(Texture2D, DepthTex)
		SHADER_PARAMETER_RDG_TEXTURE(Texture2D, VelTex)
		SHADER_PARAMETER_RDG_TEXTURE_UAV(RWTexture2D<float4>, OutMV)
		SHADER_PARAMETER(FMatrix44f, ClipToPrevClip)
		SHADER_PARAMETER(FIntPoint, RenderMin)
		SHADER_PARAMETER(FIntPoint, RenderSize)
		SHADER_PARAMETER(FIntPoint, OutMin)
		SHADER_PARAMETER(FIntPoint, OutSize)
		SHADER_PARAMETER(FIntPoint, OutExtent)
	END_SHADER_PARAMETER_STRUCT()
	static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& P) { return IsFeatureLevelSupported(P.Platform, ERHIFeatureLevel::SM5); }
};
IMPLEMENT_GLOBAL_SHADER(FADPFrameGenMotionCS, "/Plugin/ADPFrameGen/Private/FrameGenMotion.usf", "MainCS", SF_Compute);

namespace ADPFrameGen
{
	// handed over on the thread that also shows the frames, in drawing order; a frame shown without one (a loading
	// screen) simply has none
	static FCriticalSection GMotionLock;
	static TArray<FMotion, TInlineAllocator<4>> GMotionQueue;
	static void PushMotion(const FMotion& M)
	{
		FScopeLock L(&GMotionLock);
		if (GMotionQueue.Num() >= 3) GMotionQueue.RemoveAt(0);
		GMotionQueue.Add(M);
	}
	bool TakeMotion(FMotion& Out)
	{
		FScopeLock L(&GMotionLock);
		if (!GMotionQueue.Num()) return false;
		Out = GMotionQueue[0];
		GMotionQueue.RemoveAt(0);
		return true;
	}
}

class FADPFrameGenViewExt final : public FSceneViewExtensionBase
{
public:
	explicit FADPFrameGenViewExt(const FAutoRegister& R) : FSceneViewExtensionBase(R) {}
	virtual void SetupViewFamily(FSceneViewFamily&) override {}
	virtual void SetupView(FSceneViewFamily&, FSceneView&) override {}
	virtual void BeginRenderViewFamily(FSceneViewFamily&) override {}

	virtual void PrePostProcessPass_RenderThread(FRDGBuilder& GB, const FSceneView& View, const FPostProcessingInputs& Inputs) override
	{
		if (!ADPFrameGen::Enabled() || !View.bIsGameView || View.bIsSceneCapture || View.bIsReflectionCapture || View.bIsPlanarReflection) return;
		if (!View.Family || !View.Family->RenderTarget || View.Family->Views.Num() == 0 || View.Family->Views[0] != &View || !Inputs.SceneTextures) return;
		FRDGTextureRef Depth = (*Inputs.SceneTextures)->SceneDepthTexture;
		FRDGTextureRef Vel = (*Inputs.SceneTextures)->GBufferVelocityTexture;
		if (!Depth || !Vel) return;
		const FIntPoint Ext = View.Family->RenderTarget->GetSizeXY();
		const FIntRect Render = UE::FXRenderingUtils::GetRawViewRectUnsafe(View);
		const FIntRect OutR = View.UnscaledViewRect;
		if (Ext.X <= 0 || Ext.Y <= 0 || Render.Area() <= 0 || OutR.Area() <= 0) return;

		// the camera's move since the frame before (without the anti-aliasing's jitter, like the velocity buffer)
		const FMatrix VP = View.ViewMatrices.GetViewMatrix() * View.ViewMatrices.GetProjectionNoAAMatrix();
		const bool bCut = View.bCameraCut || !bHavePrev;
		const FMatrix Prev = bCut ? VP : PrevVP;
		PrevVP = VP; bHavePrev = true;

		TRefCountPtr<IPooledRenderTarget>& Slot = Ring[Next++ % UE_ARRAY_COUNT(Ring)];
		if (!Slot.IsValid() || Slot->GetDesc().Extent != Ext)
			Slot = AllocatePooledTexture(FRDGTextureDesc::Create2D(Ext, PF_FloatRGBA, FClearValueBinding::Black, TexCreate_ShaderResource | TexCreate_UAV), TEXT("ADPFrameGen.Motion"));
		if (!Slot.IsValid() || !Slot->GetRHI()) return;
		FRDGTextureRef Out = GB.RegisterExternalTexture(Slot);

		FADPFrameGenMotionCS::FParameters* P = GB.AllocParameters<FADPFrameGenMotionCS::FParameters>();
		P->DepthTex = Depth;
		P->VelTex = Vel;
		P->OutMV = GB.CreateUAV(Out);
		P->ClipToPrevClip = FMatrix44f(VP.Inverse() * Prev);
		P->RenderMin = Render.Min; P->RenderSize = Render.Size();
		P->OutMin = OutR.Min; P->OutSize = OutR.Size(); P->OutExtent = Ext;
		TShaderMapRef<FADPFrameGenMotionCS> CS(GetGlobalShaderMap(View.GetFeatureLevel()));
		FComputeShaderUtils::AddPass(GB, RDG_EVENT_NAME("ADPFrameGen motion"), CS, P, FComputeShaderUtils::GetGroupCount(Ext, 8));
		GB.SetTextureAccessFinal(Out, ERHIAccess::SRVCompute);

		const ADPFrameGen::FMotion M{Slot->GetRHI()->GetNativeResource(), uint32(Ext.X), uint32(Ext.Y), bCut};
		AddPass(GB, RDG_EVENT_NAME("ADPFrameGen motion hand-over"), [M](FRHICommandListImmediate& RHICmdList)
		{
			RHICmdList.EnqueueLambda(TEXT("ADPFrameGen motion"), [M](FRHICommandListImmediate&) { ADPFrameGen::PushMotion(M); });
		});
	}

private:
	TRefCountPtr<IPooledRenderTarget> Ring[4];
	uint32 Next = 0;
	FMatrix PrevVP = FMatrix::Identity;
	bool bHavePrev = false;
};

namespace ADPFrameGen
{
	static TSharedPtr<FADPFrameGenViewExt, ESPMode::ThreadSafe> GViewExt;
	void StartMotion() { if (!GViewExt.IsValid()) GViewExt = FSceneViewExtensions::NewExtension<FADPFrameGenViewExt>(); }
	void StopMotion() { GViewExt.Reset(); }
}
