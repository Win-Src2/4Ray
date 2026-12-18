#pragma once

#include <d3d11shader.h>

// ABI-compatible Effects11 COM interfaces and descriptors matching urender_m.dll.

struct ID3DX11Effect;
struct ID3DX11EffectGroup;
struct ID3DX11EffectTechnique;
struct ID3DX11EffectPass;
struct ID3DX11EffectType;
struct ID3DX11EffectVariable;
struct ID3DX11EffectConstantBuffer;
struct ID3DX11EffectScalarVariable;
struct ID3DX11EffectVectorVariable;
struct ID3DX11EffectMatrixVariable;
struct ID3DX11EffectStringVariable;
struct ID3DX11EffectClassInstanceVariable;
struct ID3DX11EffectInterfaceVariable;
struct ID3DX11EffectShaderResourceVariable;
struct ID3DX11EffectUnorderedAccessViewVariable;
struct ID3DX11EffectRenderTargetViewVariable;
struct ID3DX11EffectDepthStencilViewVariable;
struct ID3DX11EffectShaderVariable;
struct ID3DX11EffectBlendVariable;
struct ID3DX11EffectDepthStencilVariable;
struct ID3DX11EffectRasterizerVariable;
struct ID3DX11EffectSamplerVariable;

namespace D3DX11Effects
{
	// Custom Metro Redux extension returned by ID3DX11EffectPass::State() (sizeof == 88).
	struct IEffectState
	{
		u32 state_hash = 0;
		ID3D11BlendState* pBS = nullptr;
		ID3D11DepthStencilState* pDS = nullptr;
		ID3D11RasterizerState* pRS = nullptr;
		u32 SRef = 0;
		ID3D11DeviceChild* PS_shader = nullptr;
		ID3D11DeviceChild* VS_shader = nullptr;
		ID3D11DeviceChild* GS_shader = nullptr;
		ID3D11DeviceChild* HS_shader = nullptr;
		ID3D11DeviceChild* DS_shader = nullptr;
		ID3D11DeviceChild* CS_shader = nullptr;
	};
	static_assert(sizeof(IEffectState) == 88, "D3DX11Effects::IEffectState must be 88 bytes");
}

struct D3DX11_EFFECT_DESC
{
	u32 ConstantBuffers;
	u32 GlobalVariables;
	u32 InterfaceVariables;
	u32 Techniques;
	u32 Groups;
};
static_assert(sizeof(D3DX11_EFFECT_DESC) == 20, "D3DX11_EFFECT_DESC must be 20 bytes");

struct D3DX11_TECHNIQUE_DESC
{
	const char* Name;
	u32 Passes;
	u32 Annotations;
};
static_assert(sizeof(D3DX11_TECHNIQUE_DESC) == 16, "D3DX11_TECHNIQUE_DESC must be 16 bytes");

struct D3DX11_PASS_DESC
{
	const char* Name;
	u32 Annotations;
	u8* pIAInputSignature;
	size_t IAInputSignatureSize;
	u32 StencilRef;
	u32 SampleMask;
	float BlendFactor[4];
};
static_assert(sizeof(D3DX11_PASS_DESC) == 56, "D3DX11_PASS_DESC must be 56 bytes");

struct D3DX11_PASS_SHADER_DESC
{
	ID3DX11EffectShaderVariable* pShaderVariable;
	u32 ShaderIndex;
};
static_assert(sizeof(D3DX11_PASS_SHADER_DESC) == 16, "D3DX11_PASS_SHADER_DESC must be 16 bytes");

struct D3DX11_EFFECT_VARIABLE_DESC
{
	const char* Name;
	const char* Semantic;
	u32 Flags;
	u32 Annotations;
	u32 BufferOffset;
	u32 ExplicitBindPoint;
};
static_assert(sizeof(D3DX11_EFFECT_VARIABLE_DESC) == 32, "D3DX11_EFFECT_VARIABLE_DESC must be 32 bytes");

struct D3DX11_EFFECT_TYPE_DESC
{
	const char* TypeName;
	D3D_SHADER_VARIABLE_CLASS Class;
	D3D_SHADER_VARIABLE_TYPE Type;
	u32 Elements;
	u32 Members;
	u32 Rows;
	u32 Columns;
	u32 PackedSize;
	u32 UnpackedSize;
	u32 Stride;
};
static_assert(sizeof(D3DX11_EFFECT_TYPE_DESC) == 48, "D3DX11_EFFECT_TYPE_DESC must be 48 bytes");

struct D3DX11_EFFECT_SHADER_DESC
{
	const u8* pInputSignature;
	BOOL IsInline;
	const u8* pBytecode;
	u32 BytecodeLength;
	const char* SODecls[4];
	u32 RasterizedStream;
	u32 NumInputSignatureEntries;
	u32 NumOutputSignatureEntries;
	u32 NumPatchConstantSignatureEntries;
};
static_assert(sizeof(D3DX11_EFFECT_SHADER_DESC) == 80, "D3DX11_EFFECT_SHADER_DESC must be 80 bytes");

struct D3DX11_GROUP_DESC
{
	const char* Name;
	u32 Techniques;
	u32 Annotations;
};

struct ID3DX11EffectType
{
	virtual BOOL IsValid() = 0;
	virtual HRESULT GetDesc(D3DX11_EFFECT_TYPE_DESC* pDesc) = 0;
	virtual ID3DX11EffectType* GetMemberTypeByIndex(u32 Index) = 0;
	virtual ID3DX11EffectType* GetMemberTypeByName(const char* Name) = 0;
	virtual ID3DX11EffectType* GetMemberTypeBySemantic(const char* Semantic) = 0;
	virtual const char* GetMemberName(u32 Index) = 0;
	virtual const char* GetMemberSemantic(u32 Index) = 0;
};

struct ID3DX11EffectVariable
{
	virtual BOOL IsValid() = 0;
	virtual ID3DX11EffectType* GetType() = 0;
	virtual HRESULT GetDesc(D3DX11_EFFECT_VARIABLE_DESC* pDesc) = 0;
	virtual ID3DX11EffectVariable* GetAnnotationByIndex(u32 Index) = 0;
	virtual ID3DX11EffectVariable* GetAnnotationByName(const char* Name) = 0;
	virtual ID3DX11EffectVariable* GetMemberByIndex(u32 Index) = 0;
	virtual ID3DX11EffectVariable* GetMemberByName(const char* Name) = 0;
	virtual ID3DX11EffectVariable* GetMemberBySemantic(const char* Semantic) = 0;
	virtual ID3DX11EffectVariable* GetElement(u32 Index) = 0;
	virtual ID3DX11EffectConstantBuffer* GetParentConstantBuffer() = 0;
	virtual ID3DX11EffectScalarVariable* AsScalar() = 0;
	virtual ID3DX11EffectVectorVariable* AsVector() = 0;
	virtual ID3DX11EffectMatrixVariable* AsMatrix() = 0;
	virtual ID3DX11EffectStringVariable* AsString() = 0;
	virtual ID3DX11EffectClassInstanceVariable* AsClassInstance() = 0;
	virtual ID3DX11EffectInterfaceVariable* AsInterface() = 0;
	virtual ID3DX11EffectShaderResourceVariable* AsShaderResource() = 0;
	virtual ID3DX11EffectUnorderedAccessViewVariable* AsUnorderedAccessView() = 0;
	virtual ID3DX11EffectRenderTargetViewVariable* AsRenderTargetView() = 0;
	virtual ID3DX11EffectDepthStencilViewVariable* AsDepthStencilView() = 0;
	virtual ID3DX11EffectConstantBuffer* AsConstantBuffer() = 0;
	virtual ID3DX11EffectShaderVariable* AsShader() = 0;
	virtual ID3DX11EffectBlendVariable* AsBlend() = 0;
	virtual ID3DX11EffectDepthStencilVariable* AsDepthStencil() = 0;
	virtual ID3DX11EffectRasterizerVariable* AsRasterizer() = 0;
	virtual ID3DX11EffectSamplerVariable* AsSampler() = 0;
	virtual HRESULT SetRawValue(const void* pData, u32 Offset, u32 Count) = 0;
	virtual HRESULT GetRawValue(void* pData, u32 Offset, u32 Count) = 0;
};

struct ID3DX11EffectConstantBuffer : public ID3DX11EffectVariable
{
	virtual HRESULT SetConstantBuffer(ID3D11Buffer* pConstantBuffer) = 0;
	virtual HRESULT UndoSetConstantBuffer() = 0;
	virtual HRESULT GetConstantBuffer(ID3D11Buffer** ppConstantBuffer) = 0;
	virtual HRESULT SetTextureBuffer(ID3D11ShaderResourceView* pTextureBuffer) = 0;
	virtual HRESULT UndoSetTextureBuffer() = 0;
	virtual HRESULT GetTextureBuffer(ID3D11ShaderResourceView** ppTextureBuffer) = 0;
};

struct ID3DX11EffectShaderResourceVariable : public ID3DX11EffectVariable
{
	virtual HRESULT SetResource(ID3D11ShaderResourceView* pResource) = 0;
	virtual HRESULT GetResource(ID3D11ShaderResourceView** ppResource) = 0;
	virtual HRESULT SetResourceArray(ID3D11ShaderResourceView** ppResources, u32 Offset, u32 Count) = 0;
	virtual HRESULT GetResourceArray(ID3D11ShaderResourceView** ppResources, u32 Offset, u32 Count) = 0;
};

struct ID3DX11EffectMatrixVariable : public ID3DX11EffectVariable
{
	virtual HRESULT SetMatrix(const float* pData) = 0;
	virtual HRESULT GetMatrix(float* pData) = 0;
	virtual HRESULT SetMatrixArray(const float* pData, u32 Offset, u32 Count) = 0;
	virtual HRESULT GetMatrixArray(float* pData, u32 Offset, u32 Count) = 0;
	virtual HRESULT SetMatrixTranspose(const float* pData) = 0;
	virtual HRESULT GetMatrixTranspose(float* pData) = 0;
	virtual HRESULT SetMatrixTransposeArray(const float* pData, u32 Offset, u32 Count) = 0;
	virtual HRESULT GetMatrixTransposeArray(float* pData, u32 Offset, u32 Count) = 0;
};

struct ID3DX11EffectVectorVariable : public ID3DX11EffectVariable
{
	virtual HRESULT SetBoolVector(const BOOL* pData) = 0;
	virtual HRESULT SetIntVector(const int* pData) = 0;
	virtual HRESULT SetFloatVector(const float* pData) = 0;
	virtual HRESULT GetBoolVector(BOOL* pData) = 0;
	virtual HRESULT GetIntVector(int* pData) = 0;
	virtual HRESULT GetFloatVector(float* pData) = 0;
	virtual HRESULT SetBoolVectorArray(const BOOL* pData, u32 Offset, u32 Count) = 0;
	virtual HRESULT SetIntVectorArray(const int* pData, u32 Offset, u32 Count) = 0;
	virtual HRESULT SetFloatVectorArray(const float* pData, u32 Offset, u32 Count) = 0;
	virtual HRESULT GetBoolVectorArray(BOOL* pData, u32 Offset, u32 Count) = 0;
	virtual HRESULT GetIntVectorArray(int* pData, u32 Offset, u32 Count) = 0;
	virtual HRESULT GetFloatVectorArray(float* pData, u32 Offset, u32 Count) = 0;
};

struct ID3DX11EffectScalarVariable : public ID3DX11EffectVariable
{
	virtual HRESULT SetFloat(float Value) = 0;
	virtual HRESULT GetFloat(float* pValue) = 0;
	virtual HRESULT SetFloatArray(const float* pData, u32 Offset, u32 Count) = 0;
	virtual HRESULT GetFloatArray(float* pData, u32 Offset, u32 Count) = 0;
	virtual HRESULT SetInt(int Value) = 0;
	virtual HRESULT GetInt(int* pValue) = 0;
	virtual HRESULT SetIntArray(const int* pData, u32 Offset, u32 Count) = 0;
	virtual HRESULT GetIntArray(int* pData, u32 Offset, u32 Count) = 0;
	virtual HRESULT SetBool(BOOL Value) = 0;
	virtual HRESULT GetBool(BOOL* pValue) = 0;
	virtual HRESULT SetBoolArray(const BOOL* pData, u32 Offset, u32 Count) = 0;
	virtual HRESULT GetBoolArray(BOOL* pData, u32 Offset, u32 Count) = 0;
};

struct ID3DX11EffectShaderVariable : public ID3DX11EffectVariable
{
	virtual HRESULT GetShaderDesc(u32 ShaderIndex, D3DX11_EFFECT_SHADER_DESC* pDesc) = 0;
	virtual HRESULT GetVertexShader(u32 ShaderIndex, ID3D11VertexShader** ppVS) = 0;
	virtual HRESULT GetGeometryShader(u32 ShaderIndex, ID3D11GeometryShader** ppGS) = 0;
	virtual HRESULT GetPixelShader(u32 ShaderIndex, ID3D11PixelShader** ppPS) = 0;
	virtual HRESULT GetHullShader(u32 ShaderIndex, ID3D11HullShader** ppHS) = 0;
	virtual HRESULT GetDomainShader(u32 ShaderIndex, ID3D11DomainShader** ppDS) = 0;
	virtual HRESULT GetComputeShader(u32 ShaderIndex, ID3D11ComputeShader** ppCS) = 0;
	virtual HRESULT GetInputSignatureElementDesc(u32 ShaderIndex, u32 Element, D3D11_SIGNATURE_PARAMETER_DESC* pDesc) = 0;
	virtual HRESULT GetOutputSignatureElementDesc(u32 ShaderIndex, u32 Element, D3D11_SIGNATURE_PARAMETER_DESC* pDesc) = 0;
	virtual HRESULT GetPatchConstantSignatureElementDesc(u32 ShaderIndex, u32 Element, D3D11_SIGNATURE_PARAMETER_DESC* pDesc) = 0;
};

struct ID3DX11EffectPass
{
	virtual BOOL IsValid() = 0;
	virtual HRESULT GetDesc(D3DX11_PASS_DESC* pDesc) = 0;
	virtual HRESULT GetVertexShaderDesc(D3DX11_PASS_SHADER_DESC* pDesc) = 0;
	virtual HRESULT GetGeometryShaderDesc(D3DX11_PASS_SHADER_DESC* pDesc) = 0;
	virtual HRESULT GetPixelShaderDesc(D3DX11_PASS_SHADER_DESC* pDesc) = 0;
	virtual HRESULT GetHullShaderDesc(D3DX11_PASS_SHADER_DESC* pDesc) = 0;
	virtual HRESULT GetDomainShaderDesc(D3DX11_PASS_SHADER_DESC* pDesc) = 0;
	virtual HRESULT GetComputeShaderDesc(D3DX11_PASS_SHADER_DESC* pDesc) = 0;
	virtual ID3DX11EffectVariable* GetAnnotationByIndex(u32 Index) = 0;
	virtual ID3DX11EffectVariable* GetAnnotationByName(const char* Name) = 0;
	// Custom Metro Redux pass extensions (slots 10..11)
	virtual D3DX11Effects::IEffectState* State() = 0;
	virtual void ApplyResources(ID3D11DeviceContext* pContext) = 0;
};

struct ID3DX11EffectTechnique
{
	virtual BOOL IsValid() = 0;
	virtual HRESULT GetDesc(D3DX11_TECHNIQUE_DESC* pDesc) = 0;
	virtual ID3DX11EffectVariable* GetAnnotationByIndex(u32 Index) = 0;
	virtual ID3DX11EffectVariable* GetAnnotationByName(const char* Name) = 0;
	virtual ID3DX11EffectPass* GetPassByIndex(u32 Index) = 0;
	virtual ID3DX11EffectPass* GetPassByName(const char* Name) = 0;
};

struct ID3DX11EffectGroup
{
	virtual BOOL IsValid() = 0;
	virtual HRESULT GetDesc(D3DX11_GROUP_DESC* pDesc) = 0;
	virtual ID3DX11EffectVariable* GetAnnotationByIndex(u32 Index) = 0;
	virtual ID3DX11EffectVariable* GetAnnotationByName(const char* Name) = 0;
	virtual ID3DX11EffectTechnique* GetTechniqueByIndex(u32 Index) = 0;
	virtual ID3DX11EffectTechnique* GetTechniqueByName(const char* Name) = 0;
};

struct ID3DX11Effect : public IUnknown
{
	virtual BOOL IsValid() = 0;
	virtual HRESULT GetDesc(D3DX11_EFFECT_DESC* pDesc) = 0;
	virtual ID3DX11EffectConstantBuffer* GetConstantBufferByIndex(u32 Index) = 0;
	virtual ID3DX11EffectConstantBuffer* GetConstantBufferByName(const char* Name) = 0;
	virtual ID3DX11EffectVariable* GetVariableByIndex(u32 Index) = 0;
	virtual ID3DX11EffectVariable* GetVariableByName(const char* Name) = 0;
	virtual ID3DX11EffectVariable* GetVariableBySemantic(const char* Semantic) = 0;
	virtual ID3DX11EffectGroup* GetGroupByIndex(u32 Index) = 0;
	virtual ID3DX11EffectGroup* GetGroupByName(const char* Name) = 0;
	virtual ID3DX11EffectTechnique* GetTechniqueByIndex(u32 Index) = 0;
	virtual ID3DX11EffectTechnique* GetTechniqueByName(const char* Name) = 0;
	virtual ID3D11ClassLinkage* GetClassLinkage() = 0;
	virtual HRESULT CloneEffect(u32 Flags, ID3DX11Effect** ppClonedEffect) = 0;
	virtual HRESULT Optimize() = 0;
	virtual BOOL IsOptimized() = 0;
};

HRESULT WINAPI D3DX11CreateEffectFromMemory(
	const void* pData,
	SIZE_T DataLength,
	UINT FXFlags,
	ID3D11Device* pDevice,
	ID3DX11Effect** ppEffect);
