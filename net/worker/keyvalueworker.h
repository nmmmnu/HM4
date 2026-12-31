#ifndef _KEY_VALUE_WORKER_H
#define _KEY_VALUE_WORKER_H

#include "ilist.h"



#include "keyvaluecommands/cmd_immutable.h"		// GET, MGET, EXISTS, TTL, STRLEN, GETRANGE, HGET, HEXISTS
#include "keyvaluecommands/cmd_immutable_x.h"		// GETX, GETXR, HGETALL, HGETKEYS, HGETVALS
#include "keyvaluecommands/cmd_accumulators_x.h"	// COUNTX, COUNTXR, SUMX, SUMXR, MINX, MINXR, MAXX, MAXXR

#include "keyvaluecommands/cmd_mutable_get.h"		// GETSET, GETDEL

#include "keyvaluecommands/cmd_mutable.h"		// SET, SETEX, SETNX, SETXX, APPEND, EXPIRE, PERSIST, DEL, HSET, HDEL
#include "keyvaluecommands/cmd_mutable_x.h"		// DELX, DELXR, EXPIREX, EXPIREXR, PERSISTX, PERSISTXR, HDELALL, HPERSISTALL, HEXPIREALL

#include "keyvaluecommands/cmd_compare.h"		// EQUALS, MEQUALS, COMPARE, MCOMPARE

#include "keyvaluecommands/cmd_cas.h"			// CAS, CAD
#include "keyvaluecommands/cmd_copy.h"			// COPY, COPYNX, RENAME, RENAMENX
#include "keyvaluecommands/cmd_counter.h"		// INCR, DECR

#include "keyvaluecommands/cmd_tb.h"			// TBCONSUME, TBCOUNT

#include "keyvaluecommands/cmd_isam.h"			// IRESERVE, IGETALL, IGETKEYS, IGETVALS, IGET, IMGET, ISETALL, ISET, IDEL
#include "keyvaluecommands/cmd_piece.h"			// PIECEGETCOUNT

#include "keyvaluecommands/cmd_queue.h"			// SADD, SPOP
#include "keyvaluecommands/cmd_bitset.h"		// SETBIT, GETBIT, BITCOUNT, BITMAX
#include "keyvaluecommands/cmd_hll.h"			// PFADD, PFSET, PFCOUNT, PFJACCARD, PFMJACCARD, PFOVERLAP, PFMOVERLAP, PFINTERSECT, PFMERGE, PFBITS, PFERROR
#include "keyvaluecommands/cmd_mh.h"			// MHADD, MHSET,          MHJACCARD, MHMJACCARD,                                     MHMERGE, MHBITSs
#include "keyvaluecommands/cmd_bf.h"			// BFADD, BFRESERVE, BFEXISTS, BFMEXISTS
#include "keyvaluecommands/cmd_cbf.h"			// CBFADD, CBFADDCOUNT, CBFRESERVE, CBFCOUNT, CBFMCOUNT
#include "keyvaluecommands/cmd_cms.h"			// CMSADD, CMSADDCOUNT, CMSRESERVE, CMSCOUNT, CMSMCOUNT
#include "keyvaluecommands/cmd_cf.h"			// CFRESERVE, CFADD, CFMADD, CFREM, CFMREM, CFEXISTS, CFMEXISTS
#include "keyvaluecommands/cmd_hh.h"			// HHINCR, HHDECR, HHRESERVE, HHGET
#include "keyvaluecommands/cmd_mg.h"			// MGADD, MGRESERVE, MGGET
#include "keyvaluecommands/cmd_rs.h"			// RSADD, RSRESERVE, RSGET,        RSGETCOUNT
#include "keyvaluecommands/cmd_rb.h"			// RBADD, RBRESERVE, RBGET, RBPOP, RBGETCOUNT
//#include "keyvaluecommands/cmd_sl.h"			// SLADD, SLGET, SLGETCOUNT
#include "keyvaluecommands/cmd_geo.h"			// GEOADD, GEOREM, GEOGET, GEOMGET, GEOENCODE, GEODECODE
#include "keyvaluecommands/cmd_linearcurve.h"		// MC1GET, MC1MGET, MC1SCORE, MC1ADD, MC1REM, MC1POINT, MC1RANGE
#include "keyvaluecommands/cmd_mortoncurve2d.h"		// MC2GET, MC2MGET, MC2SCORE, MC2ADD, MC2REM, MC2POINT, MC2RANGENAIVE, MC2RANGE, MC2ENCODE, MC2DECODE
#include "keyvaluecommands/cmd_mortoncurve3d.h"		// MC3GET, MC3MGET, MC3SCORE, MC3ADD, MC3REM, MC3POINT, MC3RANGENAIVE, MC3RANGE, MC3ENCODE, MC3DECODE
#include "keyvaluecommands/cmd_mortoncurve4d.h"		// MC4GET, MC4MGET, MC4SCORE, MC4ADD, MC4REM, MC4POINT, MC4RANGENAIVE, MC4RANGE, MC4ENCODE, MC4DECODE
#include "keyvaluecommands/cmd_mortoncurve8d.h"		// MC8GET, MC8MGET, MC8SCORE, MC8ADD, MC8REM, MC8POINT, MC8RANGENAIVE, MC8RANGE, MC8ENCODE, MC8DECODE
#include "keyvaluecommands/cmd_mortoncurve16d.h"	// MC16GET, MC16MGET, MC16EXISTS, MC16SCORE, MC16ADD, MC16REM, MC16POINT, MC16RANGENAIVE, MC16RANGE, MC16ENCODE, MC16DECODE
#include "keyvaluecommands/cmd_vectors2.h"		// VADD, VREM, VGET, VGETNORMALIZED, VGETRAW, VSIMFLAT, VSIMLSH, VKSET, VKGET, VKGETNORMALIZED, VGETRAW, VKSIMFLAT

#include "keyvaluecommands/cmd_tdigest.h"		// TDADD, TDRESERVE

#include "keyvaluecommands/cmd_index.h"			// IXGET, IXMGET, IXGETINDEXES, IXADD, IXREM, IXRANGE

//#include "keyvaluecommands/cmd_mindex.h"		// IXMADD, IXMRANGE, IXMRANGEFLEX,   IXMRANGESTRICT
//#include "keyvaluecommands/cmd_tindex.h"		// IXTADD_*,         IXTRANGEFLEX_*, IXTRANGESTRICT_*
//#include "keyvaluecommands/cmd_hindex.h"		// IXHADD_*
//#include "keyvaluecommands/cmd_mindex_shared.h"	// IXMGET, IXMMGET, IXMEXISTS, IXMGETINDEXES, IXMREM
							// IXTGET, IXTMGET, IXTEXISTS, IXTGETINDEXES, IXTREM

#include "keyvaluecommands/cmd_mindex2.h"		// IXMADD, IXMREM, IXMGETINDEXES, IXMSIM1, IXMSIM

#include "keyvaluecommands/cmd_ac.h"			// ACADD_*, ACDEL_*, ACRANGE
#include "keyvaluecommands/cmd_summary_stats.h"		// SSRESERVE, SSADD, SSMERGE, SSGETALL, SSGET, SSMGET, SSADDGETALL, SSADDGET, SSADDMGET

#include "keyvaluecommands/cmd_histogram.h"		// HISTRESERVE

#include "keyvaluecommands/cmd_info.h"			// INFO, DBSIZE, VERSION, MAXKEYSIZE, MAXVALSIZE, PING, ECHO
#include "keyvaluecommands/cmd_latency.h"		// LATENCY, LATENCYHUMAN, LATENCYRESET

#include "keyvaluecommands/cmd_compat.h"		// SELECT, TYPE, TOUCH

#include "keyvaluecommands/cmd_murmur.h"		// MURMUR
#include "keyvaluecommands/cmd_random.h"		// RANDOM
#include "keyvaluecommands/cmd_uniqueid.h"		// UNIQUEID

#include "keyvaluecommands/cmd_reload.h"		// SAVE, RELOAD
#include "keyvaluecommands/cmd_system.h"		// EXIT, SHUTDOWN

#include "keyvaluecommands/cmd_test.h"			// TEST

#include "keyvaluecommands/cmd_exists_shared.h"		// MC*EXISTS, IX*EXISTS

#include "protocol/protocoldefs.h"



namespace net::worker{



	namespace registration_impl_{

		template<template<class, class, class, class> class Module, class Protocol, class MemoryManager, class DBAdapter, class RegisterPack>
		void registerModule(RegisterPack &pack){
			using M = Module<Protocol, MemoryManager, DBAdapter, RegisterPack>;

			logger<Logger::NOTICE>() << "Loading" << M::name << "module...";

			M::load(pack);
		}

		template<class Protocol, class MemoryManager, class DBAdapter, class RegisterPack, template<class, class, class, class> typename... Modules>
		void registerModulesUnwrap(RegisterPack &pack){
			// this is good idea, but definitely is wrong
			// pack.commandStorage.reserve(sizeof...(Modules));

			( registerModule<Modules, Protocol, MemoryManager, DBAdapter>(pack), ...);
		}

		template<class Protocol, class MemoryManager, class DBAdapter, class RegisterPack>
		void registerModules(RegisterPack &pack){
			using namespace commands;

			registerModulesUnwrap<Protocol, MemoryManager, DBAdapter, RegisterPack,
				Immutable	::RegisterModule,
				ImmutableX	::RegisterModule,
				Accumulators	::RegisterModule,

				Mutable		::RegisterModule,
				MutableGET	::RegisterModule,
				MutableX	::RegisterModule,
				Compare		::RegisterModule,

				CAS		::RegisterModule,
				Copy		::RegisterModule,
				Counter		::RegisterModule,

				TokenBucket	::RegisterModule,

				ISAM_cmd	::RegisterModule,
				Piece		::RegisterModule,

				Queue		::RegisterModule,
				BITSET		::RegisterModule,
				HLL		::RegisterModule,
				MH		::RegisterModule,
				BF		::RegisterModule,
				CBF		::RegisterModule,
				CMS		::RegisterModule,
				CF		::RegisterModule,
				HH		::RegisterModule,
				MG		::RegisterModule,
				RS		::RegisterModule,
				RB		::RegisterModule,
			//	SL		::RegisterModule,
				Geo		::RegisterModule,

				LinearCurve	::RegisterModule,
				MortonCurve2D	::RegisterModule,
				MortonCurve8D	::RegisterModule,

			#ifdef HAVE_UINT128_T
				MortonCurve3D	::RegisterModule,
				MortonCurve4D	::RegisterModule,
				MortonCurve16D	::RegisterModule,
			#endif

				ExistsShared	::RegisterModule,	// has to be included, if any of LinearCurve / MortonCurve* / *Index are included

				Vectors2	::RegisterModule,

				TDigest		::RegisterModule,

				Index		::RegisterModule,

			//	MultiIndex	::RegisterModule,
			//	TrigramIndex	::RegisterModule,
			//	HybridIndex	::RegisterModule,
			//	MIndexShared	::RegisterModule,	// has to be included, if any of MIndex / TIndex are included

				MultiIndex2	::RegisterModule,

				AC		::RegisterModule,
				SummaryStats	::RegisterModule,
				Histogram	::RegisterModule,

				Murmur		::RegisterModule,
				Random		::RegisterModule,
				UniqueID	::RegisterModule,

				Info		::RegisterModule,
				Latency		::RegisterModule,
				Compat		::RegisterModule,

				Reload		::RegisterModule,
				System		::RegisterModule,

				Test		::RegisterModule
			>(pack);

			pack.storageCommands.infoPrint();
		}



	} // namespace registration_impl_



	template<class Protocol, class MemoryManager, class DBAdapter, bool Profiling = false>
	struct KeyValueWorker{
		constexpr static bool LogCommands	= false;
		constexpr static auto LogCommandsLevel	= Logger::DEBUG;

	public:
		KeyValueWorker(DBAdapter &db) : db_(db){

			using namespace registration_impl_;

			struct RegisterPack{
				StorageCommands	&storageCommands;
			};

			RegisterPack pack{ storageCommands_ };

			registerModules<Protocol, MemoryManager, DBAdapter>(pack);
		}

		KeyValueWorker(KeyValueWorker &&other) noexcept = default;
		KeyValueWorker& operator=(KeyValueWorker &&other) noexcept = default;

		~KeyValueWorker() noexcept{
			assert(!system_buffer_.data() && "You forgot to shutdown!");
		}

		void shutdown(MemoryManager &mm){
			// call d-tor manually
			system_buffer_.clear(mm);
		}

	public:
		WorkerStatus operator()(IOBuffer<MemoryManager> &buffer, MemoryManager &mm){
			using Status  = protocol::ProtocolStatus;

			TM<0> tmAll	;
			TM<1> tmParse	;
			TM<2> tmExecute	;

			if constexpr(Profiling){
				tmAll.start(blob_);
			}

			// PASS

			if (buffer.size() == 0)
				return WorkerStatus::PASS;

			if constexpr(Profiling){
				tmParse.start(blob_);
			}

			const Status status = protocol_( std::string_view{ buffer } );

			if constexpr(Profiling){
				tmParse.stop();
			}

			if (status == Status::BUFFER_NOT_READ)
				return WorkerStatus::PASS;

			// ERROR

			if (status == Status::ERROR)
				return emitInternalError();

			// FETCH command

			const auto &p = protocol_.getParams();

			if (p.empty())
				return emitError<Protocol>(buffer, mm, ResultErrorMessages::SYS_PROTOCOL_BREAK);

			// FETCH command object

			auto *pcommand = storageCommands_(p.front());

			if (!pcommand)
				return emitError<Protocol>(buffer, mm, ResultErrorMessages::SYS_NOT_IMPLEMENTED);

			auto &command = *pcommand;

			// LOG command
			if constexpr(LogCommands)
				logger<LogCommandsLevel>().range(std::begin(p), std::end(p));

			commands::Result<Protocol, MemoryManager> result{ protocol_, system_buffer_, mm };

			blob_.resetAllocator();

			if constexpr(Profiling){
				tmExecute.start(blob_);
			}

			command(protocol_.getParams(), db_, result, blob_);

			if constexpr(Profiling){
				tmExecute	.stop();
				tmAll		.stop();
			}

			return translate_(result, buffer);
		}

		template<class ...Args>
		void connection_notify(Args &&...args){
			db_.connection_notify(std::forward<Args>(args)...);
		}

	private:
		template<uint64_t ID>
		struct TM{
			my_histogram_timer::Timer	*timer;
			uint64_t			point;

			void start(commands::OutputBlob &blob){
				timer = &blob.getTimerCmd(ID);

				point = timer->start();
			}

			void stop(){
				timer->stop(point);
			}
		};

	private:
		WorkerStatus translate_(commands::Result<Protocol,MemoryManager> const result, IOBuffer<MemoryManager> &buffer){

			if (system_buffer_.size() == 0){
			//	return emitError<Protocol>(buffer, ResultErrorMessages::SYS_UNHANDLED);
				return WorkerStatus::DISCONNECT_ERROR;
			};

			using cs = commands::Status;

			switch(result.getStatus()){
			case cs::DISCONNECT	: return WorkerStatus::DISCONNECT;
			case cs::SHUTDOWN  	: return WorkerStatus::SHUTDOWN;
			case cs::OK		: break;
			}

			// don't move, swap,
			// there may be some input data in system_buffer_

			using std::swap;
			swap(system_buffer_, buffer);

			return WorkerStatus::WRITE;
		}

	private:
		using StorageCommands = commands::StorageCommands<Protocol, MemoryManager, DBAdapter>;

		Protocol		protocol_		;
		DBAdapter		&db_			;

		StorageCommands		storageCommands_	;

		commands::OutputBlob	blob_			;

		IOBuffer<MemoryManager>	system_buffer_		;

	private:
		static_assert(Protocol::MAX_PARAMS <= commands::OutputBlob::ContainerSize	);
		static_assert(Protocol::MAX_PARAMS <= commands::OutputBlob::ParamContainerSize	);
	};



} // namespace



#endif
