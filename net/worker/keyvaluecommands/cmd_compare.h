#include "base.h"
#include "mystring.h"

namespace net::worker::commands::Compare{

	namespace impl_{

		constexpr static std::string_view cmpToStr(int cmp){
			if (cmp == 0)
				return "0";

			return cmp < 0 ? "-1" : "1";
		}

	} // namespace impl_

	template<typename Protocol, typename MemoryManager, typename DBAdapter>
	struct EQUALS : BaseCommandRO<Protocol,MemoryManager,DBAdapter>{

		EQUALS() : BaseCommandRO<Protocol,MemoryManager,DBAdapter>("EQUALS", std::begin(cmd__), std::end(cmd__)){}

		void process(ParamContainer const &p, DBAdapter &db, Result<Protocol,MemoryManager> &result, OutputBlob &) final{
			return process__(p, db, result);
		}

	private:
		// EQUALS key1 key2
		static void process__(ParamContainer const &p, DBAdapter &db, Result<Protocol,MemoryManager> &result){
			if (p.size() != 3)
				return result.set_error(ResultErrorMessages::NEED_EXACT_PARAMS_1);

			const auto &key1 = p[1];

			if (!hm4::Pair::isKeyValid(key1))
				return result.set_error(ResultErrorMessages::EMPTY_KEY);

			const auto &key2 = p[2];

			if (!hm4::Pair::isKeyValid(key2))
				return result.set_error(ResultErrorMessages::EMPTY_KEY);

			auto const s1 = hm4::getPairVal(*db, key1);
			auto const s2 = hm4::getPairVal(*db, key2);

			bool const cmp = equals(s1.data(), s1.size(), s2.data(), s2.size());

			return result.set(cmp);
		}

	private:
		constexpr inline static std::string_view cmd__[] = {
			"equals",	"EQUALS"
		};

	};



	template<typename Protocol, typename MemoryManager, typename DBAdapter>
	struct MEQUALS : BaseCommandRO<Protocol,MemoryManager,DBAdapter>{

		MEQUALS() : BaseCommandRO<Protocol,MemoryManager,DBAdapter>("MEQUALS", std::begin(cmd__), std::end(cmd__)){}

		void process(ParamContainer const &p, DBAdapter &db, Result<Protocol,MemoryManager> &result, OutputBlob &blob) final{
			return process__(p, db, result, blob);
		}

	private:
		// MEQUALS key1 key2
		static void process__(ParamContainer const &p, DBAdapter &db, Result<Protocol,MemoryManager> &result, OutputBlob &blob){
			auto const varg = 2;

			if (p.size() < varg + 1)
				return result.set_error(ResultErrorMessages::NEED_GROUP_PARAMS_2);

			const auto &key1 = p[1];

			if (!hm4::Pair::isKeyValid(key1))
				return result.set_error(ResultErrorMessages::EMPTY_KEY);

			for(auto itk = std::begin(p) + varg; itk != std::end(p); ++itk)
				if (!hm4::Pair::isKeyValid(*itk))
					return result.set_error(ResultErrorMessages::EMPTY_KEY);

			auto const s1 = hm4::getPairVal(*db, key1);

			auto &container  = blob.construct<OutputBlob::SmallContainer>();

			for(auto itk = std::begin(p) + varg; itk != std::end(p); ++itk){
				auto const s2 = hm4::getPairVal(*db, *itk);

				bool const cmp = equals(s1.data(), s1.size(), s2.data(), s2.size());

				container.push_back(cmp ? "1" : "0");
			}

			return result.set_container(container);
		}

	private:
		constexpr inline static std::string_view cmd__[] = {
			"mequals",	"MEQUALS"
		};

	};



	template<typename Protocol, typename MemoryManager, typename DBAdapter>
	struct COMPARE : BaseCommandRO<Protocol,MemoryManager,DBAdapter>{

		COMPARE() : BaseCommandRO<Protocol,MemoryManager,DBAdapter>("COMPARE", std::begin(cmd__), std::end(cmd__)){}

		void process(ParamContainer const &p, DBAdapter &db, Result<Protocol,MemoryManager> &result, OutputBlob &) final{
			return process__(p, db, result);
		}

	private:
		// COMPARE key1 key2
		static void process__(ParamContainer const &p, DBAdapter &db, Result<Protocol,MemoryManager> &result){
			if (p.size() != 3)
				return result.set_error(ResultErrorMessages::NEED_EXACT_PARAMS_1);

			const auto &key1 = p[1];

			if (!hm4::Pair::isKeyValid(key1))
				return result.set_error(ResultErrorMessages::EMPTY_KEY);

			const auto &key2 = p[2];

			if (!hm4::Pair::isKeyValid(key2))
				return result.set_error(ResultErrorMessages::EMPTY_KEY);

			auto const s1 = hm4::getPairVal(*db, key1);
			auto const s2 = hm4::getPairVal(*db, key2);

			int const cmp = compare(s1.data(), s1.size(), s2.data(), s2.size());

			using namespace impl_;

			return result.set_number_sv(cmpToStr(cmp));
		}

	private:
		constexpr inline static std::string_view cmd__[] = {
			"compare"	,	"COMPARE"	,
			"comp"		,	"COMP"		,
			"memcmp"	,	"MEMCMP"
		};

	};



	template<typename Protocol, typename MemoryManager, typename DBAdapter>
	struct MCOMPARE : BaseCommandRO<Protocol,MemoryManager,DBAdapter>{

		MCOMPARE() : BaseCommandRO<Protocol,MemoryManager,DBAdapter>("MCOMPARE", std::begin(cmd__), std::end(cmd__)){}

		void process(ParamContainer const &p, DBAdapter &db, Result<Protocol,MemoryManager> &result, OutputBlob &blob) final{
			return process__(p, db, result, blob);
		}

	private:
		// MCOMPARE key1 key2
		static void process__(ParamContainer const &p, DBAdapter &db, Result<Protocol,MemoryManager> &result, OutputBlob &blob){
			auto const varg = 2;

			if (p.size() < varg + 1)
				return result.set_error(ResultErrorMessages::NEED_GROUP_PARAMS_2);

			const auto &key1 = p[1];

			if (!hm4::Pair::isKeyValid(key1))
				return result.set_error(ResultErrorMessages::EMPTY_KEY);

			for(auto itk = std::begin(p) + varg; itk != std::end(p); ++itk)
				if (!hm4::Pair::isKeyValid(*itk))
					return result.set_error(ResultErrorMessages::EMPTY_KEY);

			auto const s1 = hm4::getPairVal(*db, key1);

			auto &container  = blob.construct<OutputBlob::SmallContainer>();

			for(auto itk = std::begin(p) + varg; itk != std::end(p); ++itk){
				auto const s2 = hm4::getPairVal(*db, *itk);

				int const cmp = compare(s1.data(), s1.size(), s2.data(), s2.size());

				using namespace impl_;

				container.push_back(cmpToStr(cmp));
			}

			return result.set_container(container);
		}

	private:
		constexpr inline static std::string_view cmd__[] = {
			"mcompare"	,	"MCOMPARE",
			"mcomp"		,	"MCOMP"
		};

	};



	template<typename Protocol, typename MemoryManager, typename DBAdapter, typename RegisterPack>
	struct RegisterModule{
		constexpr inline static std::string_view name	= "compare";

		static void load(RegisterPack &pack){
			return registerCommands<Protocol, MemoryManager, DBAdapter, RegisterPack,
				EQUALS		,
				MEQUALS		,
				COMPARE		,
				MCOMPARE
			>(pack);
		}
	};



} // namespace

