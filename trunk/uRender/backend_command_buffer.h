#pragma once

// Multithreaded backend command buffer and replay queue.
// Ported from urender_m.dll (backend_mt_record.cpp / backend_mt_replay.cpp).

constexpr u32 kBackendChunkDwords = 0x2000u; // 32 KiB per command chunk (0x8000 bytes)
constexpr u32 kBackendVbMemBytes  = 0x8000u; // 32 KiB staged VB slice
constexpr u32 kBackendVbSizeBytes = 0x100000u; // 1 MiB ring dynamic VB

enum backend_cmd_opcode : u32
{
	bcmd_eod              = 0x70000000u, // orig: 1879048192
	bcmd_nop              = 0x70000001u, // orig: 1879048193
	bcmd_clear_rtv        = 0x70000002u, // orig: 1879048194
	bcmd_clear_dsv        = 0x70000003u, // orig: 1879048195
	bcmd_set_rtargets     = 0x70000004u, // orig: 1879048196
	bcmd_set_effect       = 0x70000005u, // orig: 1879048197
	bcmd_set_textures     = 0x70000006u, // orig: 1879048198
	bcmd_set_texture      = 0x70000007u, // orig: 1879048199
	bcmd_set_clipplane    = 0x70000008u, // orig: 1879048200
	bcmd_clear_clipplanes = 0x70000009u, // orig: 1879048201
	bcmd_set_viewport     = 0x7000000Au, // orig: 1879048202
	bcmd_set_filtering    = 0x7000000Bu, // orig: 1879048203
	bcmd_set_stencilref   = 0x7000000Cu, // orig: 1879048204
	bcmd_set_geometry     = 0x7000000Du, // orig: 1879048205
	bcmd_draw_instanced   = 0x7000000Eu, // orig: 1879048206
	bcmd_draw_indexed     = 0x7000000Fu, // orig: 1879048207
	bcmd_draw_nonindexed  = 0x70000010u, // orig: 1879048208
	bcmd_draw_squad       = 0x70000011u, // orig: 1879048209
	bcmd_phase            = 0x70000012u, // orig: 1879048210
	bcmd_set_w            = 0x70000013u, // orig: 1879048211
	bcmd_set_v            = 0x70000014u, // orig: 1879048212
	bcmd_set_p            = 0x70000015u, // orig: 1879048213
	bcmd_cvar_set_matrix  = 0x70000016u, // orig: 1879048214
	bcmd_cvar_set_vector  = 0x70000017u, // orig: 1879048215
	bcmd_cvar_set_array   = 0x70000018u, // orig: 1879048216
	bcmd_cvar_set_int     = 0x70000019u, // orig: 1879048217
	bcmd_occq_begin       = 0x7000001Au, // orig: 1879048218
	bcmd_occq_end         = 0x7000001Bu, // orig: 1879048219
	bcmd_occq_pred_begin  = 0x7000001Cu, // orig: 1879048220
	bcmd_occq_pred_end    = 0x7000001Du, // orig: 1879048221
	bcmd_occq_cond_begin  = 0x7000001Eu, // orig: 1879048222
	bcmd_occq_cond_end    = 0x7000001Fu, // orig: 1879048223
	bcmd_dispatch         = 0x70000020u, // orig: 1879048224
	bcmd_set_sbuffer      = 0x70000021u, // orig: 1879048225
	bcmd_copy_resource    = 0x70000024u, // orig: 1879048228
	bcmd_nop_25           = 0x70000025u, // orig: 1879048229
	bcmd_callback         = 0x70000026u, // orig: 1879048230
	bcmd_pix_begin        = 0x70000028u, // orig: 1879048232
	bcmd_pix_end          = 0x70000029u, // orig: 1879048233
	bcmd_enable_depth_rng = 0x7000002Au, // orig: 1879048234
	bcmd_set_depth_range  = 0x7000002Bu, // orig: 1879048235
};

void backend_kickoff();
void* backend_alloc();
void cb_replay(u32* commands);

struct backend_commandbuffer
{
	u32* buffer = nullptr;
	u32 wptr = 0;

	backend_commandbuffer();
	~backend_commandbuffer() = default;

	u32* begin(u32 command, u32 size);
	u32* begin_a16(u32 command, u32 offs, u32 size);

	void put(u32* dst, float& value);
	void put(u32* dst, int value);
	void put(u32* dst, u32 value);
	void put(u32* dst, const void* value);
	void put(u32* dst, const _vec4<float>& value);
	void put(u32* dst, const _vector& value);
	void put(u32* dst, const Fmatrix43& value);
	void put(u32* dst, const Fmatrix& value);

	int empty() const { return wptr == 0; }
	void new_chunk();
};
static_assert(sizeof(backend_commandbuffer) == 16, "backend_commandbuffer must be 16 bytes");

// Packed instancing draw command parameter word (sizeof == 4).
union drawinst
{
	struct
	{
		u16 icount;
		u16 istride;
	};
	u32 command = 0;
};
static_assert(sizeof(drawinst) == 4, "drawinst must be 4 bytes");

// Background replay worker queue for recorded command buffers & dynamic VB chunks (sizeof == 104).
class backend_replay
{
public:
	struct unit
	{
		u32* chunk = nullptr;
		u32 vpos = 0;
		u32 vsize = 0;
		fastdelegate::FastDelegate<void()> callback;
	};
	static_assert(sizeof(unit) == 32, "backend_replay::unit must be 32 bytes");

	threading::spin_lock workset_lock;
	u_vector<unit, allocator_t, u16> workset;
	u_vector<u32*, allocator_t, u16> workset_free;
	volatile u32 chunk_submitted = 0;
	volatile u32 chunk_processed = 0;
	threading::semaphore chunk_ready;
	threading::semaphore chunk_fence;
	volatile int exitflag = 0;

	backend_replay() = default;
	~backend_replay() = default;

	u32* getfreechunk();
	void start();
	void stop();
	u32 submit(u32*& chunk);
	void submit_callback(fastdelegate::FastDelegate<void()>& task);
	void submit_vb(u32*& vb, u32 pos, u32 size);
	void wait_fence(volatile u32 fence);
	void worker(void* param);
};
static_assert(sizeof(backend_replay) == 104, "backend_replay must be 104 bytes");

extern backend_replay backend_player;
extern threading::mutex backend_lock;
extern u32 backend_thread_id;
extern int backend_serial;
