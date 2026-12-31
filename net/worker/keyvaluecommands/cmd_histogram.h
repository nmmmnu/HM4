#include "base.h"
#include "pair_vfactory.h"
#include "myhistogram.h"

#include "boxplot.h"

#include <algorithm>	// count
#include <numeric>	// sum

namespace net::worker::commands::Histogram{
	namespace impl_{
		constexpr size_t		BAR_MAX_WIDTH	= 14;
		constexpr std::string_view	BAR_FULL	= "#####" "#####" "#####" "#####";
	//	constexpr std::string_view	BAR_FULL	= "▪▪▪▪▪" "▪▪▪▪▪" "▪▪▪▪▪" "▪▪▪▪▪";
		constexpr std::string_view	BAR_EMPTY	= "     " "     " "     " "     ";

		constexpr std::string_view	FMT_MASK_LN	= "( ... {:>10} ] {:10} {:8.2f} {:8.2f} {:.{}}{:.{}}\n";

		constexpr size_t		HUMAN_MAX_WIDTH	= 64;

		using my_histogram::HistogramLite;
		using my_histogram::Histogram;

		size_t const MAX_BUCKETS = Histogram::MAX_BUCKETS;

		static_assert(Histogram::MAX_BUCKETS <= OutputBlob::SmallContainerSize);



		template<size_t N>
		std::string_view formatDouble(double d, std::array<char, N> &buffer){
			constexpr static auto fmt_mask = FMT_COMPILE("{:+015.15f}");

			auto const result = fmt::format_to_n(buffer.data(), buffer.size(), fmt_mask, d);

			if (result.out == std::end(buffer))
				return {};
			else
				return { buffer.data(), result.size };
		}

		template<typename DBAdapter>
		const Histogram::count_type *getHistogramPtr(DBAdapter &db, std::string_view key, size_t bytes){
			if (const auto *pair = hm4::getPairPtrWithSize(*db, key, bytes); pair)
				return hm4::getValAs<const Histogram::count_type>(pair);
			else
				return nullptr;
		}

		template<typename DBAdapter>
		Histogram::count_type *getHistogramMutPtr(DBAdapter &db, std::string_view key, size_t bytes){
			if (auto *pair = hm4::getPairPtrWithSize(*db, key, bytes); pair)
				return hm4::getValAs<Histogram::count_type>(pair);
			else
				return nullptr;
		}



		template<typename DBAdapter, typename Hist>
		const Histogram::count_type *mergeHistogram(DBAdapter &db, Hist const &hist,
							ParamContainer::const_iterator begin, ParamContainer::const_iterator end,
								OutputBlob &blob){
			const
			Histogram::count_type *single	= nullptr;
			Histogram::count_type *buckets	= nullptr;

			for(auto it = begin; it != end; ++it){
				auto const key = *it;

				const auto *src = getHistogramPtr(db, key, hist.bytes());

				if (!src)
					continue;

				if (buckets){
					hist.mergeAppend(buckets, src);
					continue;
				}

				if (!single){
					// first item
					single = src;
				}else{
					// second item
					buckets = blob.allocateBytes<Histogram::count_type>(Histogram::BufferSize);

					hist.mergeCopy(buckets, single);
					hist.mergeAppend(buckets, src);
				}
			}

			if (buckets)
				return buckets;

			if (single)
				return single;

			// empty range
			buckets = blob.allocateBytes<Histogram::count_type>(Histogram::BufferSize);

			hist.clear(buckets);

			return buckets;
		}



		// HISTADD 1,2,3,4,5,6 key item item
		template<bool B, typename Protocol, typename MemoryManager, typename DBAdapter>
		void HISTMUT_process(ParamContainer const &p, DBAdapter &db, Result<Protocol,MemoryManager> &result, OutputBlob &blob){

			struct HISTMUT_Factory : hm4::PairFactory::IFactoryAction<1, 1, HISTMUT_Factory>{
				using Pair	= hm4::Pair;
				using Base	= hm4::PairFactory::IFactoryAction<1, 1, HISTMUT_Factory>;
				using Histogram	= my_histogram::Histogram;

				using It	= ParamContainer::const_iterator;

				constexpr HISTMUT_Factory(std::string_view const key, const Pair *pair, Histogram const &hist, It begin, It end) :
								Base::IFactoryAction	(key, hist.bytes(), pair),
								hist			(hist	),
								begin			(begin	),
								end			(end	){}

				void action(Pair *pair) const{
					auto *buckets = hm4::getValAs<Histogram::count_type>(pair);

					for(auto it = begin; it != end; ++it){
						auto const item = from_string<Histogram::value_type>(*it);
						hist(buckets, item, std::bool_constant<B>{});
					}
				}

			private:
				Histogram const	&hist;
				It		begin;
				It		end;
			};



			auto const varg = 3;

			if (p.size() < varg + 1)
				return result.set_error(ResultErrorMessages::NEED_GROUP_PARAMS_3);

			const auto &key		= p[2];

			if (!hm4::Pair::isKeyValid(key))
				return result.set_error(ResultErrorMessages::EMPTY_KEY);

			auto &hist = blob.construct<Histogram>(p[1]);

			if (!hist)
				return result.set_error(ResultErrorMessages::INVALID_PARAMETERS);

			const auto *pair = hm4::getPairPtrWithSize(*db, key, hist.bytes());

			HISTMUT_Factory factory{ key, pair, hist, std::begin(p) + varg, std::end(p) };

			insertHintVFactory(*db, pair, factory);

			return result.set();
		}



		// HISTPERCENTILE 1,2,3,4,5,6 key item
		template<bool B, typename Protocol, typename MemoryManager, typename DBAdapter>
		void HISTPERCENTILE_process(ParamContainer const &p, DBAdapter &db, Result<Protocol,MemoryManager> &result, OutputBlob &blob){
			if (p.size() != 3 + 1)
				return result.set_error(ResultErrorMessages::NEED_EXACT_PARAMS_3);

			auto const &key = p[2];

			if (!hm4::Pair::isKeyValid(key))
				return result.set_error(ResultErrorMessages::EMPTY_KEY);

			auto &hist = blob.construct<Histogram>(p[1]);

			if (!hist)
				return result.set_error(ResultErrorMessages::INVALID_PARAMETERS);

			const auto *buckets = getHistogramPtr(db, key, hist.bytes());

			if (!buckets)
				return result.set("0.0");

			// auto const percentile = std::clamp<uint64_t>(from_string<uint64_t>(p[3]), 0, 100);
			auto const percentile = std::clamp<double>(to_double_def(p[3]), 0.0, 1.0);

			auto const pp = hist.getPercentile<B>(buckets, percentile);

			to_string_buffer_t buffer;

			return result.set(formatDouble(pp, buffer));
		}



		// HISTMPERCENTILE 1,2,3,4,5,6 key item item...
		template<bool B, typename Protocol, typename MemoryManager, typename DBAdapter>
		void HISTMPERCENTILE_process(ParamContainer const &p, DBAdapter &db, Result<Protocol,MemoryManager> &result, OutputBlob &blob){
			auto const varg = 3;

			if (p.size() < varg + 1)
				return result.set_error(ResultErrorMessages::NEED_GROUP_PARAMS_3);

			auto const &key = p[2];

			if (!hm4::Pair::isKeyValid(key))
				return result.set_error(ResultErrorMessages::EMPTY_KEY);

			auto &hist = blob.construct<Histogram>(p[1]);

			if (!hist)
				return result.set_error(ResultErrorMessages::INVALID_PARAMETERS);

			const auto *buckets = getHistogramPtr(db, key, hist.bytes());

			auto &container = blob.construct<OutputBlob::SmallContainer>();

			if (!buckets){
				for(auto it = std::begin(p) + varg; it != std::end(p); ++it)
					container.push_back("0.0");

				return result.set_container(container);
			}

			auto &bcontainer = blob.construct<OutputBlob::SmallBufferContainer>();

			for(auto it = std::begin(p) + varg; it != std::end(p); ++it){
				// auto const percentile = std::clamp<uint64_t>(from_string<uint64_t>(*it), 0, 100);
				auto const percentile = std::clamp<double>(to_double_def(*it), 0.0, 1.0);

				auto const pp = hist.getPercentile<B>(buckets, percentile);

				bcontainer.push_back();

				container.push_back(formatDouble(pp, bcontainer.back()));
			}

			return result.set_container(container);
		}



		// HISTMEDIAN 1,2,3,4,5,6 key
		template<bool B, typename Protocol, typename MemoryManager, typename DBAdapter>
		void HISTMEDIAN_process(ParamContainer const &p, DBAdapter &db, Result<Protocol,MemoryManager> &result, OutputBlob &blob){
			if (p.size() != 2 + 1)
				return result.set_error(ResultErrorMessages::NEED_EXACT_PARAMS_2);

			auto const &key = p[2];

			if (!hm4::Pair::isKeyValid(key))
				return result.set_error(ResultErrorMessages::EMPTY_KEY);

			auto &hist = blob.construct<Histogram>(p[1]);

			if (!hist)
				return result.set_error(ResultErrorMessages::INVALID_PARAMETERS);

			const auto *buckets = getHistogramPtr(db, key, hist.bytes());

			if (!buckets)
				return result.set("0.0");

			// auto const percentile = std::clamp<uint64_t>(from_string<uint64_t>(p[3]), 0, 100);
			auto const percentile = 0.5;

			auto const pp = hist.getPercentile<B>(buckets, percentile);

			to_string_buffer_t buffer;

			return result.set(formatDouble(pp, buffer));
		}



		constexpr size_t		BoxPlotWidth = 80;
		using BoxPlotBuffer		= std::array<char, BoxPlotWidth>;
		using BoxPlotBufferContainer	= StaticVector<BoxPlotBuffer, OutputBlob::SmallContainerSize>;

		// HISTBOXPLOT 1,2,3,4,5,6 key key
		template<bool B, typename Protocol, typename MemoryManager, typename DBAdapter>
		void HISTBOXPLOT_process(ParamContainer const &p, DBAdapter &db, Result<Protocol,MemoryManager> &result, OutputBlob &blob){
			auto const varg = 2;

			if (p.size() < varg + 1)
				return result.set_error(ResultErrorMessages::NEED_GROUP_PARAMS_2);

			for(auto itk = std::begin(p) + varg; itk != std::end(p); ++itk)
				if (auto const &key = *itk; !hm4::Pair::isKeyValid(key))
					return result.set_error(ResultErrorMessages::EMPTY_KEY);

			auto &hist = blob.construct<Histogram>(p[1]);

			if (!hist)
				return result.set_error(ResultErrorMessages::INVALID_PARAMETERS);

			auto *buckets = mergeHistogram(db, hist, std::begin(p) + varg, std::end(p), blob);

			// buckets guaranteed not zero

			auto &container  = blob.construct<OutputBlob::SmallContainer>();
			auto &bcontainer = blob.construct<OutputBlob::SmallBufferContainer>();

			auto _ = [&](double percentile){
				double const pp = hist.getPercentile<B>(buckets, percentile);
				bcontainer.push_back();
				container.push_back(formatDouble(pp, bcontainer.back()));
			};

			_(0.00);
			_(0.25);
			_(0.50);
			_(0.75);
			_(1.00);

			return result.set_container(container);
		}



		// HISTBOXPLOTHUMAN 1,2,3,4,5,6 key key
		template<bool B, typename Protocol, typename MemoryManager, typename DBAdapter>
		void HISTBOXPLOTHUMAN_process(ParamContainer const &p, DBAdapter &db, Result<Protocol,MemoryManager> &result, OutputBlob &blob){
			auto const varg = 2;

			if (p.size() < varg + 1)
				return result.set_error(ResultErrorMessages::NEED_GROUP_PARAMS_2);

			for(auto itk = std::begin(p) + varg; itk != std::end(p); ++itk)
				if (auto const &key = *itk; !hm4::Pair::isKeyValid(key))
					return result.set_error(ResultErrorMessages::EMPTY_KEY);

			auto &hist = blob.construct<Histogram>(p[1]);

			if (!hist)
				return result.set_error(ResultErrorMessages::INVALID_PARAMETERS);

			auto *buckets = mergeHistogram(db, hist, std::begin(p) + varg, std::end(p), blob);

			// buckets guaranteed not zero

			BoxPlotBuffer buffer;

			auto const sv = box_plot::draw(
				{
					hist.getPercentile<B>(buckets, 0.00),
					hist.getPercentile<B>(buckets, 0.25),
					hist.getPercentile<B>(buckets, 0.50),
					hist.getPercentile<B>(buckets, 0.75),
					hist.getPercentile<B>(buckets, 1.00)
				}, buffer
			);

			return result.set(sv);
		}



		// HISTMBOXPLOTHUMAN 1,2,3,4,5,6 key key
		template<bool B, typename Protocol, typename MemoryManager, typename DBAdapter>
		void HISTMBOXPLOTHUMAN_process(ParamContainer const &p, DBAdapter &db, Result<Protocol,MemoryManager> &result, OutputBlob &blob){
			auto const varg = 2;

			if (p.size() < varg + 1)
				return result.set_error(ResultErrorMessages::NEED_GROUP_PARAMS_2);

			for(auto itk = std::begin(p) + varg; itk != std::end(p); ++itk)
				if (!hm4::Pair::isKeyValid(*itk))
					return result.set_error(ResultErrorMessages::EMPTY_KEY);

			auto &hist = blob.construct<Histogram>(p[1]);

			if (!hist)
				return result.set_error(ResultErrorMessages::INVALID_PARAMETERS);

			using DataContainer = StaticVector<std::array<double, 5>, OutputBlob::SmallContainerSize>;

			auto &dcontainer  = blob.construct<DataContainer>();

			auto min = std::numeric_limits<double>::max();
			auto max = std::numeric_limits<double>::min();

			for(auto itk = std::begin(p) + varg; itk != std::end(p); ++itk){
				const auto *buckets = getHistogramPtr(db, *itk, hist.bytes());

				if (!buckets){
					dcontainer.push_back({}); // zeroing...
				}else{
					dcontainer.push_back({
						hist.getPercentile<B>(buckets, 0.00),
						hist.getPercentile<B>(buckets, 0.25),
						hist.getPercentile<B>(buckets, 0.50),
						hist.getPercentile<B>(buckets, 0.75),
						hist.getPercentile<B>(buckets, 1.00)
					});

					if (dcontainer.back()[0] < min)
						min = dcontainer.back()[0];

					if (dcontainer.back()[4] > max)
						max = dcontainer.back()[4];
				}
			}

			auto &container  = blob.construct<OutputBlob::SmallContainer>();
			auto &bcontainer = blob.construct<BoxPlotBufferContainer>();

			for(auto const &data : dcontainer){
				bcontainer.push_back();
				auto const sv = box_plot::draw(min, max, data, bcontainer.back());
				container.push_back(sv);
			}

			return result.set_container(container);
		}



		enum class Similarity : uint8_t{
			OVERLAP	,
			JACCARD	,
			DICE	,
			COSINE
		};

		template<Similarity OP, typename T>
		double jaccard(HistogramLite &hist, const T *A, const T *B){
			if constexpr(OP == Similarity::OVERLAP){
				return hist.overlap(A, B);
			}

			if constexpr(OP == Similarity::JACCARD){
				return hist.jaccard(A, B);
			}

			if constexpr(OP == Similarity::DICE){
				return hist.dice(A, B);
			}

			if constexpr(OP == Similarity::COSINE){
				return hist.cosine(A, B);
			}

			return 0.0;
		}

		// HISTJACCARD 1,2,3,4,5,6 key key...
		template<Similarity OP, typename Protocol, typename MemoryManager, typename DBAdapter>
		void HISTJACCARD_process(ParamContainer const &p, DBAdapter &db, Result<Protocol,MemoryManager> &result){
			if (p.size() != 3 + 1)
				return result.set_error(ResultErrorMessages::NEED_EXACT_PARAMS_3);

			auto const &keyA = p[2];

			if (!hm4::Pair::isKeyValid(keyA))
				return result.set_error(ResultErrorMessages::EMPTY_KEY);

			auto const &keyB = p[3];

			if (!hm4::Pair::isKeyValid(keyB))
				return result.set_error(ResultErrorMessages::EMPTY_KEY);

			HistogramLite hist{ p[1] };

			if (!hist)
				return result.set_error(ResultErrorMessages::INVALID_PARAMETERS);

			const auto *bucketsA = getHistogramPtr(db, keyA, hist.bytes());
			const auto *bucketsB = getHistogramPtr(db, keyB, hist.bytes());

			if (!bucketsA || !bucketsB)
				return result.set("0.0");

			auto const pp = jaccard<OP>(hist, bucketsA, bucketsB);

			to_string_buffer_t buffer;

			return result.set(formatDouble(pp, buffer));
		}

		// HISTMJACCARD 1,2,3,4,5,6 key key...
		template<Similarity OP, typename Protocol, typename MemoryManager, typename DBAdapter>
		void HISTMJACCARD_process(ParamContainer const &p, DBAdapter &db, Result<Protocol,MemoryManager> &result, OutputBlob &blob){
			auto const varg = 3;

			if (p.size() < varg + 1)
				return result.set_error(ResultErrorMessages::NEED_GROUP_PARAMS_3);

			auto const &keyA = p[2];

			if (!hm4::Pair::isKeyValid(keyA))
				return result.set_error(ResultErrorMessages::EMPTY_KEY);

			for(auto itk = std::begin(p) + varg; itk != std::end(p); ++itk)
				if (!hm4::Pair::isKeyValid(*itk))
					return result.set_error(ResultErrorMessages::EMPTY_KEY);

			HistogramLite hist{ p[1] };

			if (!hist)
				return result.set_error(ResultErrorMessages::INVALID_PARAMETERS);

			auto &container  = blob.construct<OutputBlob::SmallContainer>();

			const auto *bucketsA = getHistogramPtr(db, keyA, hist.bytes());

			if (!bucketsA){
				for(auto itk = std::begin(p) + varg; itk != std::end(p); ++itk)
					container.push_back("0.0");

				return result.set_container(container);
			}

			auto &bcontainer = blob.construct<OutputBlob::SmallBufferContainer>();

			for(auto itk = std::begin(p) + varg; itk != std::end(p); ++itk){
				const auto *bucketsB = getHistogramPtr(db, *itk, hist.bytes());

				if (!bucketsB){
					container.push_back("0.0");
					continue;
				}

				auto const pp = jaccard<OP>(hist, bucketsA, bucketsB);

				bcontainer.push_back();

				container.push_back(formatDouble(pp, bcontainer.back()));
			}

			return result.set_container(container);
		}

	} // namespace impl_



	template<typename Protocol, typename MemoryManager, typename DBAdapter>
	struct HISTRESERVE : BaseCommandRW<Protocol,MemoryManager,DBAdapter>{

		HISTRESERVE() : BaseCommandRW<Protocol,MemoryManager,DBAdapter>("HISTRESERVE", std::begin(cmd__), std::end(cmd__)){}

		void process(ParamContainer const &p, DBAdapter &db, Result<Protocol,MemoryManager> &result, OutputBlob &) final{
			return process__(p, db, result);
		}

	private:
		// HISTRESERVE 1,2,3,4,5,6 key

		static void process__(ParamContainer const &p, DBAdapter &db, Result<Protocol,MemoryManager> &result){
			if (p.size() != 2 + 1)
				return result.set_error(ResultErrorMessages::NEED_EXACT_PARAMS_2);

			const auto &key		= p[2];

			if (!hm4::Pair::isKeyValid(key))
				return result.set_error(ResultErrorMessages::EMPTY_KEY);

			const auto &schema	= p[1];

			using namespace impl_;

			HistogramLite hist{ schema };

			if (!hist)
				return result.set_error(ResultErrorMessages::INVALID_PARAMETERS);

			hm4::insertV<hm4::PairFactory::Reserve>(*db, key, hist.bytes());

			return result.set_1();
		}

	private:
		constexpr inline static std::string_view cmd__[] = {
			"histreserve",	"HISTRESERVE"
		};

	};



	template<typename Protocol, typename MemoryManager, typename DBAdapter>
	struct HISTSETALL : BaseCommandRW<Protocol,MemoryManager,DBAdapter>{

		HISTSETALL() : BaseCommandRW<Protocol,MemoryManager,DBAdapter>("HISTSETALL", std::begin(cmd__), std::end(cmd__)){}

		void process(ParamContainer const &p, DBAdapter &db, Result<Protocol,MemoryManager> &result, OutputBlob &blob) final{
			return process__(p, db, result, blob);
		}

	private:
		// HISTSET 1,2,3,4,5,6 key value value...
		static void process__(ParamContainer const &p, DBAdapter &db, Result<Protocol,MemoryManager> &result, OutputBlob &blob){
			auto const varg  = 3;

			if (p.size() < varg)
				return result.set_error(ResultErrorMessages::NEED_GROUP_PARAMS_3);

			const auto &key		= p[2];

			if (!hm4::Pair::isKeyValid(key))
				return result.set_error(ResultErrorMessages::EMPTY_KEY);

			using namespace impl_;

			auto &hist = blob.construct<HistogramLite>(p[1]);

			if (!hist)
				return result.set_error(ResultErrorMessages::INVALID_PARAMETERS);

			if (hist.size() != p.size() - varg)
				return result.set_error(ResultErrorMessages::INVALID_PARAMETERS);

			const auto *pair = hm4::getPairPtrWithSize(*db, key, hist.bytes());

			HISTSETALL_Factory factory{ key, pair, hist, std::begin(p) + varg, std::end(p) };

			insertHintVFactory(*db, pair, factory);

			return result.set();
		}

	private:
		struct HISTSETALL_Factory : hm4::PairFactory::IFactoryAction<1, 1, HISTSETALL_Factory>{
			using Pair	= hm4::Pair;
			using Base	= hm4::PairFactory::IFactoryAction<1, 1, HISTSETALL_Factory>;
			using Histogram	= my_histogram::HistogramLite;

			using It	= OutputBlob::Container::const_iterator;

			constexpr HISTSETALL_Factory(std::string_view const key, const Pair *pair, Histogram const &hist, It begin, It end) :
							Base::IFactoryAction	(key, hist.bytes(), pair),
							hist			(hist	),
							begin			(begin	),
							end			(end	){}

			void action(Pair *pair) const{
				auto *buckets = hm4::getValAs<Histogram::count_type>(pair);

				size_t index = 0;
				for(auto it = begin; it != end; ++it){
					auto const value = from_string<Histogram::count_type>(*it);

					hist.setBucket(buckets, index++, value);
				}
			}

		private:
			Histogram const	&hist;
			It		begin;
			It		end;
		};

	private:
		constexpr inline static std::string_view cmd__[] = {
			"histsetall",	"HISTSETALL"
		};
	};



	template<typename Protocol, typename MemoryManager, typename DBAdapter>
	struct HISTSET : BaseCommandRW<Protocol,MemoryManager,DBAdapter>{

		HISTSET() : BaseCommandRW<Protocol,MemoryManager,DBAdapter>("HISTSET", std::begin(cmd__), std::end(cmd__)){}

		void process(ParamContainer const &p, DBAdapter &db, Result<Protocol,MemoryManager> &result, OutputBlob &blob) final{
			return process__(p, db, result, blob);
		}

	private:
		// HISTSET 1,2,3,4,5,6 key index value [index value]...
		static void process__(ParamContainer const &p, DBAdapter &db, Result<Protocol,MemoryManager> &result, OutputBlob &blob){
			auto const varg  = 3;
			auto const vstep = 2;

			if (p.size() < varg + vstep || (p.size() - varg) % vstep != 0)
				return result.set_error(ResultErrorMessages::NEED_GROUP_PARAMS_4);

			const auto &key		= p[2];

			if (!hm4::Pair::isKeyValid(key))
				return result.set_error(ResultErrorMessages::EMPTY_KEY);

			using namespace impl_;

			auto &hist = blob.construct<HistogramLite>(p[1]);

			if (!hist)
				return result.set_error(ResultErrorMessages::INVALID_PARAMETERS);

			const auto *pair = hm4::getPairPtrWithSize(*db, key, hist.bytes());

			HISTSET_Factory factory{ key, pair, hist, std::begin(p) + varg, std::end(p) };

			insertHintVFactory(*db, pair, factory);

			return result.set();
		}

	private:
		struct HISTSET_Factory : hm4::PairFactory::IFactoryAction<1, 1, HISTSET_Factory>{
			using Pair	= hm4::Pair;
			using Base	= hm4::PairFactory::IFactoryAction<1, 1, HISTSET_Factory>;
			using Histogram	= my_histogram::HistogramLite;

			using It	= OutputBlob::Container::const_iterator;

			constexpr HISTSET_Factory(std::string_view const key, const Pair *pair, Histogram const &hist, It begin, It end) :
							Base::IFactoryAction	(key, hist.bytes(), pair),
							hist			(hist	),
							begin			(begin	),
							end			(end	){}

			void action(Pair *pair) const{
				auto const vstep = 2;

				auto *buckets = hm4::getValAs<Histogram::count_type>(pair);

				for(auto it = begin; it != end; it += vstep){
					auto const index = from_string<size_t			>(*(it + 0));

					if (index >= hist.size())
						continue;

					auto const value = from_string<Histogram::count_type	>(*(it + 1));

					hist.setBucket(buckets, index, value);
				}
			}

		private:
			Histogram const	&hist;
			It		begin;
			It		end;
		};

	private:
		constexpr inline static std::string_view cmd__[] = {
			"histset",	"HISTSET"
		};
	};



	template<typename Protocol, typename MemoryManager, typename DBAdapter>
	struct HISTADD : BaseCommandRW<Protocol,MemoryManager,DBAdapter>{

		HISTADD() : BaseCommandRW<Protocol,MemoryManager,DBAdapter>("HISTADD", std::begin(cmd__), std::end(cmd__)){}

		// HISTADD 1,2,3,4,5,6 key item item...
		void process(ParamContainer const &p, DBAdapter &db, Result<Protocol,MemoryManager> &result, OutputBlob &blob) final{
			using namespace impl_;

			return HISTMUT_process<true>(p, db, result, blob);
		}

	private:
		constexpr inline static std::string_view cmd__[] = {
			"histadd",	"HISTADD"
		};
	};



	template<typename Protocol, typename MemoryManager, typename DBAdapter>
	struct HISTREM : BaseCommandRW<Protocol,MemoryManager,DBAdapter>{

		HISTREM() : BaseCommandRW<Protocol,MemoryManager,DBAdapter>("HISTREM", std::begin(cmd__), std::end(cmd__)){}

		// HISTREM 1,2,3,4,5,6 key item item...
		void process(ParamContainer const &p, DBAdapter &db, Result<Protocol,MemoryManager> &result, OutputBlob &blob) final{
			using namespace impl_;

			return HISTMUT_process<false>(p, db, result, blob);
		}

	private:
		constexpr inline static std::string_view cmd__[] = {
			"histrem",	"HISTREM"
		};
	};



	template<typename Protocol, typename MemoryManager, typename DBAdapter>
	struct HISTCOUNTERS : BaseCommandRO<Protocol,MemoryManager,DBAdapter>{

		HISTCOUNTERS() : BaseCommandRO<Protocol,MemoryManager,DBAdapter>("HISTCOUNTERS", std::begin(cmd__), std::end(cmd__)){}

		void process(ParamContainer const &p, DBAdapter &db, Result<Protocol,MemoryManager> &result, OutputBlob &blob) final{
			return process__(p, db, result, blob);
		}

	private:
		// HISTCOUNTERS 1,2,3,4,5,6 key key...
		static void process__(ParamContainer const &p, DBAdapter &db, Result<Protocol,MemoryManager> &result, OutputBlob &blob){
			auto const varg = 2;

			if (p.size() < varg + 1)
				return result.set_error(ResultErrorMessages::NEED_GROUP_PARAMS_2);

			for(auto itk = std::begin(p) + varg; itk != std::end(p); ++itk)
				if (auto const &key = *itk; !hm4::Pair::isKeyValid(key))
					return result.set_error(ResultErrorMessages::EMPTY_KEY);

			using namespace impl_;

			HistogramLite hist{ p[1] };

			if (!hist)
				return result.set_error(ResultErrorMessages::INVALID_PARAMETERS);

			auto *buckets = mergeHistogram(db, hist, std::begin(p) + varg, std::end(p), blob);

			// buckets guaranteed not zero

			auto &container  = blob.construct<OutputBlob::SmallContainer>();
			auto &bcontainer = blob.construct<OutputBlob::SmallBufferContainer>();

			for(size_t i = 0; i < hist.size(); ++i){
				auto const count = hist(buckets, i);
				bcontainer.push_back();
				container.push_back(to_string(count, bcontainer.back()));
			}

			return result.set_container(container);
		}

	private:
		constexpr inline static std::string_view cmd__[] = {
			"histcounters",	"HISTCOUNTERS"
		};
	};



	template<typename Protocol, typename MemoryManager, typename DBAdapter>
	struct HISTCOUNT : BaseCommandRO<Protocol,MemoryManager,DBAdapter>{

		HISTCOUNT() : BaseCommandRO<Protocol,MemoryManager,DBAdapter>("HISTCOUNT", std::begin(cmd__), std::end(cmd__)){}

		void process(ParamContainer const &p, DBAdapter &db, Result<Protocol,MemoryManager> &result, OutputBlob &) final{
			return process__(p, db, result);
		}

	private:
		// HISTCOUNT 1,2,3,4,5,6 key key...

		static void process__(ParamContainer const &p, DBAdapter &db, Result<Protocol,MemoryManager> &result){
			auto const varg = 2;

			if (p.size() < varg + 1)
				return result.set_error(ResultErrorMessages::NEED_GROUP_PARAMS_2);

			for(auto itk = std::begin(p) + varg; itk != std::end(p); ++itk)
				if (auto const &key = *itk; !hm4::Pair::isKeyValid(key))
					return result.set_error(ResultErrorMessages::EMPTY_KEY);

			using namespace impl_;

			HistogramLite hist{ p[1] };

			if (!hist)
				return result.set_error(ResultErrorMessages::INVALID_PARAMETERS);

			// guess what, we do not need to merge.

			Histogram::count_type count = 0;

			for(auto itk = std::begin(p) + varg; itk != std::end(p); ++itk){
				auto const &key = *itk;

				const auto *buckets = getHistogramPtr(db, key, hist.bytes());

				if (buckets)
					count += hist.getCount(buckets);
			}

			return result.set(count);
		}

	private:
		constexpr inline static std::string_view cmd__[] = {
			"histcount",	"HISTCOUNT"
		};
	};



	template<typename Protocol, typename MemoryManager, typename DBAdapter>
	struct HISTMEAN : BaseCommandRO<Protocol,MemoryManager,DBAdapter>{

		HISTMEAN() : BaseCommandRO<Protocol,MemoryManager,DBAdapter>("HISTMEAN", std::begin(cmd__), std::end(cmd__)){}

		void process(ParamContainer const &p, DBAdapter &db, Result<Protocol,MemoryManager> &result, OutputBlob &blob) final{
			return process__(p, db, result, blob);
		}

	private:
		// HISTMEAN 1,2,3,4,5,6 key key...

		static void process__(ParamContainer const &p, DBAdapter &db, Result<Protocol,MemoryManager> &result, OutputBlob &blob){
			auto const varg = 2;

			if (p.size() < varg + 1)
				return result.set_error(ResultErrorMessages::NEED_GROUP_PARAMS_2);

			for(auto itk = std::begin(p) + varg; itk != std::end(p); ++itk)
				if (auto const &key = *itk; !hm4::Pair::isKeyValid(key))
					return result.set_error(ResultErrorMessages::EMPTY_KEY);

			using namespace impl_;

			auto &hist = blob.construct<Histogram>(p[1]);

			if (!hist)
				return result.set_error(ResultErrorMessages::INVALID_PARAMETERS);

			auto *buckets = mergeHistogram(db, hist, std::begin(p) + varg, std::end(p), blob);

			// buckets guaranteed not zero

			auto const mm = hist.getMean(buckets);

			to_string_buffer_t buffer;

			return result.set(formatDouble(mm, buffer));
		}

	private:
		constexpr inline static std::string_view cmd__[] = {
			"histmean",	"HISTMEAN"
		};
	};



	template<typename Protocol, typename MemoryManager, typename DBAdapter>
	struct HISTMERGE : BaseCommandRW<Protocol,MemoryManager,DBAdapter>{

		HISTMERGE() : BaseCommandRW<Protocol,MemoryManager,DBAdapter>("HISTMERGE", std::begin(cmd__), std::end(cmd__)){}

		void process(ParamContainer const &p, DBAdapter &db, Result<Protocol,MemoryManager> &result, OutputBlob &blob) final{
			return process__(p, db, result, blob);
		}

	private:
		// HISTMERGE 1,2,3,4,5,6 key key2 key2...
		static void process__(ParamContainer const &p, DBAdapter &db, Result<Protocol,MemoryManager> &result, OutputBlob &blob){
			auto const varg = 3;

			if (p.size() < varg + 1)
				return result.set_error(ResultErrorMessages::NEED_GROUP_PARAMS_3);

			auto const &key = p[2];

			if (!hm4::Pair::isKeyValid(key))
				return result.set_error(ResultErrorMessages::EMPTY_KEY);

			for(auto itk = std::begin(p) + varg; itk != std::end(p); ++itk)
				if (!hm4::Pair::isKeyValid(*itk))
					return result.set_error(ResultErrorMessages::EMPTY_KEY);

			using namespace impl_;

			HistogramLite hist{ p[1] };

			if (!hist)
				return result.set_error(ResultErrorMessages::INVALID_PARAMETERS);

			//const auto *buckets = getHistogramPtr(db, key, hist.bytes());

			auto &container  = blob.construct<Histogram::CounterVector>();

			for(auto itk = std::begin(p) + varg; itk != std::end(p); ++itk)
				if (const auto *pp = getHistogramPtr(db, *itk, hist.bytes()); pp)
					container.push_back(pp);

			// shortcut exit
			if (container.empty()){
				logger<Logger::DEBUG>() << "HISTMERGE:" << "no histogram, no op";

				return result.set();
			}

			const auto *pair = hm4::getPairPtrWithSize(*db, key, hist.bytes());

			if (!pair && container.size() == 1){
				logger<Logger::DEBUG>() << "HISTMERGE:" << "single histogram with missing destination key, copy";

				std::string_view value = {
					reinterpret_cast<const char *>(container.front()),
					hist.bytes()
				};

				hm4::insert(*db, key, value);

				return result.set();
			}

			HISTMERGE_Factory factory{ key, pair, hist, std::begin(container), std::end(container) };

			insertHintVFactory(*db, pair, factory);

			return result.set();
		}

	private:
		struct HISTMERGE_Factory : hm4::PairFactory::IFactoryAction<1, 1, HISTMERGE_Factory>{
			using Pair		= hm4::Pair;
			using Base		= hm4::PairFactory::IFactoryAction<1, 1, HISTMERGE_Factory>;
			using HistogramLite	= impl_::HistogramLite;

			using It		= HistogramLite::CounterVector::const_iterator;

			constexpr HISTMERGE_Factory(std::string_view const key, const Pair *pair, HistogramLite const &hist, It begin, It end) :
							Base::IFactoryAction	(key, hist.bytes(), pair),
							hist			(hist	),
							begin			(begin	),
							end			(end	){}

			void action(Pair *pair) const{
				auto *buckets = hm4::getValAs<HistogramLite::count_type>(pair);

				// buckets are prepared and cleaned if needed

				for(auto it = begin; it != end; ++it)
					hist.mergeAppend(buckets, *it); // guaranteed not null
			}

		private:
			HistogramLite const	&hist;
			It			begin;
			It			end;
		};

	private:
		constexpr inline static std::string_view cmd__[] = {
			"histmerge",	"HISTMERGE"
		};
	};



	template<typename Protocol, typename MemoryManager, typename DBAdapter>
	struct HISTHUMAN : BaseCommandRO<Protocol,MemoryManager,DBAdapter>{

		HISTHUMAN() : BaseCommandRO<Protocol,MemoryManager,DBAdapter>("HISTHUMAN", std::begin(cmd__), std::end(cmd__)){}

		void process(ParamContainer const &p, DBAdapter &db, Result<Protocol,MemoryManager> &result, OutputBlob &blob) final{
			return process__(p, db, result, blob);
		}

	private:
		// HISTHUMAN 1,2,3,4,5,6 key key...

		static void process__(ParamContainer const &p, DBAdapter &db, Result<Protocol,MemoryManager> &result, OutputBlob &blob){
			auto const varg = 2;

			if (p.size() < varg + 1)
				return result.set_error(ResultErrorMessages::NEED_GROUP_PARAMS_2);

			for(auto itk = std::begin(p) + varg; itk != std::end(p); ++itk)
				if (auto const &key = *itk; !hm4::Pair::isKeyValid(key))
					return result.set_error(ResultErrorMessages::EMPTY_KEY);

			using namespace impl_;

			auto &hist = blob.construct<Histogram>(p[1]);

			if (!hist)
				return result.set_error(ResultErrorMessages::INVALID_PARAMETERS);

			auto *buckets = mergeHistogram(db, hist, std::begin(p) + varg, std::end(p), blob);

			// buckets guaranteed not zero

			auto &buffer  = blob.allocate<std::array<char, BUFFER_SIZE> >();

			      auto *ptr = buffer.data();
			const auto *end = buffer.data() + buffer.size();

			auto const hresult = hist.get(buckets, BAR_MAX_WIDTH);

			for(size_t i = 0; i < hist.size(); ++i){
				auto const &row = hresult.events[i];

				size_t const remaining = static_cast<size_t>(end - ptr);

				auto const res = [&](){
					if (row.label != std::numeric_limits<Histogram::value_type>::max()){
						return fmt::format_to_n(
							ptr,
							remaining,
							FMT_COMPILE(FMT_MASK_LN),

							row.label,

							static_cast<size_t>(row.value),

							row.pct,
							row.pctCumulative,

							BAR_FULL,	row.bars,
							BAR_EMPTY,	BAR_MAX_WIDTH - row.bars
						);
					}else{
						return fmt::format_to_n(
							ptr,
							remaining,
							FMT_COMPILE(FMT_MASK_LN),

							"Inf",

							static_cast<size_t>(row.value),

							row.pct,
							row.pctCumulative,

							BAR_FULL,	row.bars,
							BAR_EMPTY,	BAR_MAX_WIDTH - row.bars
						);
					}
				}();

				if (res.size > remaining)
					return result.set(ERROR_MESSAGE);

				ptr = res.out;
			}

			return result.set(
				std::string_view{
					buffer.data(),
					static_cast<size_t>(ptr - buffer.data())
				}
			);
		}

	private:
		constexpr static size_t			BUFFER_SIZE	= impl_::HUMAN_MAX_WIDTH * impl_::MAX_BUCKETS;

		constexpr static std::string_view	ERROR_MESSAGE	= "INTERNAL ERROR IN HISTHUMAN, PLEASE REPORT A BUG!";

	private:
		constexpr static size_t			BAR_MAX_WIDTH	= impl_::BAR_MAX_WIDTH	;
		constexpr static std::string_view	BAR_FULL	= impl_::BAR_FULL	;
		constexpr static std::string_view	BAR_EMPTY	= impl_::BAR_EMPTY	;

	private:
		constexpr inline static std::string_view cmd__[] = {
			"histhuman",	"HISTHUMAN"
		};
	};



	template<typename Protocol, typename MemoryManager, typename DBAdapter>
	struct HISTPERCENTILE : BaseCommandRO<Protocol,MemoryManager,DBAdapter>{

		HISTPERCENTILE() : BaseCommandRO<Protocol,MemoryManager,DBAdapter>("HISTPERCENTILE", std::begin(cmd__), std::end(cmd__)){}

		void process(ParamContainer const &p, DBAdapter &db, Result<Protocol,MemoryManager> &result, OutputBlob &blob) final{
			using namespace impl_;

			return HISTPERCENTILE_process<0>(p, db, result, blob);
		}

	private:
		constexpr inline static std::string_view cmd__[] = {
			"histpercentile",	"HISTPERCENTILE"
		};
	};



	template<typename Protocol, typename MemoryManager, typename DBAdapter>
	struct HISTPERCENTILELINEAR : BaseCommandRO<Protocol,MemoryManager,DBAdapter>{

		HISTPERCENTILELINEAR() : BaseCommandRO<Protocol,MemoryManager,DBAdapter>("HISTPERCENTILELINEAR", std::begin(cmd__), std::end(cmd__)){}

		void process(ParamContainer const &p, DBAdapter &db, Result<Protocol,MemoryManager> &result, OutputBlob &blob) final{
			using namespace impl_;

			return HISTPERCENTILE_process<1>(p, db, result, blob);
		}

	private:
		constexpr inline static std::string_view cmd__[] = {
			"histpercentilelinear",	"HISTPERCENTILELINEAR"
		};
	};



	template<typename Protocol, typename MemoryManager, typename DBAdapter>
	struct HISTMPERCENTILE : BaseCommandRO<Protocol,MemoryManager,DBAdapter>{

		HISTMPERCENTILE() : BaseCommandRO<Protocol,MemoryManager,DBAdapter>("HISTMPERCENTILE", std::begin(cmd__), std::end(cmd__)){}

		void process(ParamContainer const &p, DBAdapter &db, Result<Protocol,MemoryManager> &result, OutputBlob &blob) final{
			using namespace impl_;

			return HISTMPERCENTILE_process<0>(p, db, result, blob);
		}

	private:
		constexpr inline static std::string_view cmd__[] = {
			"histmpercentile",	"HISTMPERCENTILE"
		};
	};



	template<typename Protocol, typename MemoryManager, typename DBAdapter>
	struct HISTMPERCENTILELINEAR : BaseCommandRO<Protocol,MemoryManager,DBAdapter>{

		HISTMPERCENTILELINEAR() : BaseCommandRO<Protocol,MemoryManager,DBAdapter>("HISTMPERCENTILELINEAR", std::begin(cmd__), std::end(cmd__)){}

		void process(ParamContainer const &p, DBAdapter &db, Result<Protocol,MemoryManager> &result, OutputBlob &blob) final{
			using namespace impl_;

			return HISTMPERCENTILE_process<1>(p, db, result, blob);
		}

	private:
		constexpr inline static std::string_view cmd__[] = {
			"histmpercentilelinear",	"HISTMPERCENTILELINEAR"
		};
	};



	template<typename Protocol, typename MemoryManager, typename DBAdapter>
	struct HISTMEDIAN : BaseCommandRO<Protocol,MemoryManager,DBAdapter>{

		HISTMEDIAN() : BaseCommandRO<Protocol,MemoryManager,DBAdapter>("HISTMEDIAN", std::begin(cmd__), std::end(cmd__)){}

		void process(ParamContainer const &p, DBAdapter &db, Result<Protocol,MemoryManager> &result, OutputBlob &blob) final{
			using namespace impl_;

			return HISTMEDIAN_process<0>(p, db, result, blob);
		}

	private:
		constexpr inline static std::string_view cmd__[] = {
			"histmedian",	"HISTMEDIAN"
		};
	};



	template<typename Protocol, typename MemoryManager, typename DBAdapter>
	struct HISTMEDIANLINEAR : BaseCommandRO<Protocol,MemoryManager,DBAdapter>{

		HISTMEDIANLINEAR() : BaseCommandRO<Protocol,MemoryManager,DBAdapter>("HISTMEDIANLINEAR", std::begin(cmd__), std::end(cmd__)){}

		void process(ParamContainer const &p, DBAdapter &db, Result<Protocol,MemoryManager> &result, OutputBlob &blob) final{
			using namespace impl_;

			return HISTMEDIAN_process<1>(p, db, result, blob);
		}

	private:
		constexpr inline static std::string_view cmd__[] = {
			"histmedianlinear",	"HISTMEDIANLINEAR"
		};
	};



	template<typename Protocol, typename MemoryManager, typename DBAdapter>
	struct HISTBOXPLOT : BaseCommandRO<Protocol,MemoryManager,DBAdapter>{

		HISTBOXPLOT() : BaseCommandRO<Protocol,MemoryManager,DBAdapter>("HISTBOXPLOT", std::begin(cmd__), std::end(cmd__)){}

		void process(ParamContainer const &p, DBAdapter &db, Result<Protocol,MemoryManager> &result, OutputBlob &blob) final{
			using namespace impl_;

			return HISTBOXPLOT_process<0>(p, db, result, blob);
		}

	private:
		constexpr inline static std::string_view cmd__[] = {
			"histboxplot",	"HISTBOXPLOT"
		};
	};



	template<typename Protocol, typename MemoryManager, typename DBAdapter>
	struct HISTBOXPLOTLINEAR : BaseCommandRO<Protocol,MemoryManager,DBAdapter>{

		HISTBOXPLOTLINEAR() : BaseCommandRO<Protocol,MemoryManager,DBAdapter>("HISTBOXPLOTLINEAR", std::begin(cmd__), std::end(cmd__)){}

		void process(ParamContainer const &p, DBAdapter &db, Result<Protocol,MemoryManager> &result, OutputBlob &blob) final{
			using namespace impl_;

			return HISTBOXPLOT_process<1>(p, db, result, blob);
		}

	private:
		constexpr inline static std::string_view cmd__[] = {
			"histboxplotlinear",	"HISTBOXPLOTLINEAR"
		};
	};



	template<typename Protocol, typename MemoryManager, typename DBAdapter>
	struct HISTBOXPLOTHUMAN : BaseCommandRO<Protocol,MemoryManager,DBAdapter>{

		HISTBOXPLOTHUMAN() : BaseCommandRO<Protocol,MemoryManager,DBAdapter>("HISTBOXPLOTHUMAN", std::begin(cmd__), std::end(cmd__)){}

		void process(ParamContainer const &p, DBAdapter &db, Result<Protocol,MemoryManager> &result, OutputBlob &blob) final{
			using namespace impl_;

			return HISTBOXPLOTHUMAN_process<0>(p, db, result, blob);
		}

	private:
		constexpr inline static std::string_view cmd__[] = {
			"histboxplothuman",	"HISTBOXPLOTHUMAN"
		};
	};



	template<typename Protocol, typename MemoryManager, typename DBAdapter>
	struct HISTBOXPLOTLINEARHUMAN : BaseCommandRO<Protocol,MemoryManager,DBAdapter>{

		HISTBOXPLOTLINEARHUMAN() : BaseCommandRO<Protocol,MemoryManager,DBAdapter>("HISTBOXPLOTLINEARHUMAN", std::begin(cmd__), std::end(cmd__)){}

		void process(ParamContainer const &p, DBAdapter &db, Result<Protocol,MemoryManager> &result, OutputBlob &blob) final{
			using namespace impl_;

			return HISTBOXPLOTHUMAN_process<1>(p, db, result, blob);
		}

	private:
		constexpr inline static std::string_view cmd__[] = {
			"histboxplotlinearhuman",	"HISTBOXPLOTLINEARHUMAN"
		};
	};



	template<typename Protocol, typename MemoryManager, typename DBAdapter>
	struct HISTMBOXPLOTHUMAN : BaseCommandRO<Protocol,MemoryManager,DBAdapter>{

		HISTMBOXPLOTHUMAN() : BaseCommandRO<Protocol,MemoryManager,DBAdapter>("HISTMBOXPLOTHUMAN", std::begin(cmd__), std::end(cmd__)){}

		void process(ParamContainer const &p, DBAdapter &db, Result<Protocol,MemoryManager> &result, OutputBlob &blob) final{
			using namespace impl_;

			return HISTMBOXPLOTHUMAN_process<0>(p, db, result, blob);
		}

	private:
		constexpr inline static std::string_view cmd__[] = {
			"histmboxplothuman",	"HISTMBOXPLOTHUMAN"
		};
	};



	template<typename Protocol, typename MemoryManager, typename DBAdapter>
	struct HISTMBOXPLOTLINEARHUMAN : BaseCommandRO<Protocol,MemoryManager,DBAdapter>{

		HISTMBOXPLOTLINEARHUMAN() : BaseCommandRO<Protocol,MemoryManager,DBAdapter>("HISTMBOXPLOTLINEARHUMAN", std::begin(cmd__), std::end(cmd__)){}

		void process(ParamContainer const &p, DBAdapter &db, Result<Protocol,MemoryManager> &result, OutputBlob &blob) final{
			using namespace impl_;

			return HISTMBOXPLOTHUMAN_process<1>(p, db, result, blob);
		}

	private:
		constexpr inline static std::string_view cmd__[] = {
			"histmboxplotlinearhuman",	"HISTMBOXPLOTLINEARHUMAN"
		};
	};



	template<typename Protocol, typename MemoryManager, typename DBAdapter>
	struct HISTOVERLAP : BaseCommandRO<Protocol,MemoryManager,DBAdapter>{

		HISTOVERLAP() : BaseCommandRO<Protocol,MemoryManager,DBAdapter>("HISTOVERLAP", std::begin(cmd__), std::end(cmd__)){}

		void process(ParamContainer const &p, DBAdapter &db, Result<Protocol,MemoryManager> &result, OutputBlob &) final{
			return impl_::HISTJACCARD_process<OP>(p, db, result);
		}

	private:
		constexpr static auto OP = impl_::Similarity::OVERLAP;

	private:
		constexpr inline static std::string_view cmd__[] = {
			"histoverlap",	"HISTOVERLAP"
		};
	};



	template<typename Protocol, typename MemoryManager, typename DBAdapter>
	struct HISTJACCARD : BaseCommandRO<Protocol,MemoryManager,DBAdapter>{

		HISTJACCARD() : BaseCommandRO<Protocol,MemoryManager,DBAdapter>("HISTJACCARD", std::begin(cmd__), std::end(cmd__)){}

		void process(ParamContainer const &p, DBAdapter &db, Result<Protocol,MemoryManager> &result, OutputBlob &) final{
			return impl_::HISTJACCARD_process<OP>(p, db, result);
		}

	private:
		constexpr static auto OP = impl_::Similarity::JACCARD;

	private:
		constexpr inline static std::string_view cmd__[] = {
			"histjaccard",	"HISTJACCARD"
		};
	};



	template<typename Protocol, typename MemoryManager, typename DBAdapter>
	struct HISTDICE : BaseCommandRO<Protocol,MemoryManager,DBAdapter>{

		HISTDICE() : BaseCommandRO<Protocol,MemoryManager,DBAdapter>("HISTDICE", std::begin(cmd__), std::end(cmd__)){}

		void process(ParamContainer const &p, DBAdapter &db, Result<Protocol,MemoryManager> &result, OutputBlob &) final{
			return impl_::HISTJACCARD_process<OP>(p, db, result);
		}

	private:
		constexpr static auto OP = impl_::Similarity::DICE;

	private:
		constexpr inline static std::string_view cmd__[] = {
			"histdice",	"HISTDICE"
		};
	};



	template<typename Protocol, typename MemoryManager, typename DBAdapter>
	struct HISTCOSINE : BaseCommandRO<Protocol,MemoryManager,DBAdapter>{

		HISTCOSINE() : BaseCommandRO<Protocol,MemoryManager,DBAdapter>("HISTCOSINE", std::begin(cmd__), std::end(cmd__)){}

		void process(ParamContainer const &p, DBAdapter &db, Result<Protocol,MemoryManager> &result, OutputBlob &) final{
			return impl_::HISTJACCARD_process<OP>(p, db, result);
		}

	private:
		constexpr static auto OP = impl_::Similarity::COSINE;

	private:
		constexpr inline static std::string_view cmd__[] = {
			"histcosine",	"HISTCOSINE"
		};
	};



	template<typename Protocol, typename MemoryManager, typename DBAdapter>
	struct HISTMOVERLAP : BaseCommandRO<Protocol,MemoryManager,DBAdapter>{

		HISTMOVERLAP() : BaseCommandRO<Protocol,MemoryManager,DBAdapter>("HISTMOVERLAP", std::begin(cmd__), std::end(cmd__)){}

		void process(ParamContainer const &p, DBAdapter &db, Result<Protocol,MemoryManager> &result, OutputBlob &blob) final{
			return impl_::HISTMJACCARD_process<OP>(p, db, result, blob);
		}

	private:
		constexpr static auto OP = impl_::Similarity::OVERLAP;

	private:
		constexpr inline static std::string_view cmd__[] = {
			"histmoverlap",	"HISTMOVERLAP"
		};
	};



	template<typename Protocol, typename MemoryManager, typename DBAdapter>
	struct HISTMJACCARD : BaseCommandRO<Protocol,MemoryManager,DBAdapter>{

		HISTMJACCARD() : BaseCommandRO<Protocol,MemoryManager,DBAdapter>("HISTMJACCARD", std::begin(cmd__), std::end(cmd__)){}

		void process(ParamContainer const &p, DBAdapter &db, Result<Protocol,MemoryManager> &result, OutputBlob &blob) final{
			return impl_::HISTMJACCARD_process<OP>(p, db, result, blob);
		}

	private:
		constexpr static auto OP = impl_::Similarity::JACCARD;

	private:
		constexpr inline static std::string_view cmd__[] = {
			"histmjaccard",	"HISTMJACCARD"
		};
	};



	template<typename Protocol, typename MemoryManager, typename DBAdapter>
	struct HISTMDICE : BaseCommandRO<Protocol,MemoryManager,DBAdapter>{

		HISTMDICE() : BaseCommandRO<Protocol,MemoryManager,DBAdapter>("HISTMDICE", std::begin(cmd__), std::end(cmd__)){}

		void process(ParamContainer const &p, DBAdapter &db, Result<Protocol,MemoryManager> &result, OutputBlob &blob) final{
			return impl_::HISTMJACCARD_process<OP>(p, db, result, blob);
		}

	private:
		constexpr static auto OP = impl_::Similarity::DICE;

	private:
		constexpr inline static std::string_view cmd__[] = {
			"histmdice",	"HISTMDICE"
		};
	};



	template<typename Protocol, typename MemoryManager, typename DBAdapter>
	struct HISTMCOSINE : BaseCommandRO<Protocol,MemoryManager,DBAdapter>{

		HISTMCOSINE() : BaseCommandRO<Protocol,MemoryManager,DBAdapter>("HISTMCOSINE", std::begin(cmd__), std::end(cmd__)){}

		void process(ParamContainer const &p, DBAdapter &db, Result<Protocol,MemoryManager> &result, OutputBlob &blob) final{
			return impl_::HISTMJACCARD_process<OP>(p, db, result, blob);
		}

	private:
		constexpr static auto OP = impl_::Similarity::COSINE;

	private:
		constexpr inline static std::string_view cmd__[] = {
			"histmcosine",	"HISTMCOSINE"
		};
	};



	template<typename Protocol, typename MemoryManager, typename DBAdapter, typename RegisterPack>
	struct RegisterModule{
		constexpr inline static std::string_view name	= "histogram";

		static void load(RegisterPack &pack){
			return registerCommands<Protocol, MemoryManager, DBAdapter, RegisterPack,
				HISTRESERVE		,

				HISTSETALL		,
				HISTSET			,

				HISTADD			,
				HISTREM			,

				HISTCOUNTERS		,
				HISTCOUNT		,
				HISTMEAN		,

				HISTMERGE		,

				HISTHUMAN		,

				// percentiles

				HISTPERCENTILE		,	HISTPERCENTILELINEAR	,
				HISTMPERCENTILE		,	HISTMPERCENTILELINEAR	,
				HISTMEDIAN		,	HISTMEDIANLINEAR	,
				HISTBOXPLOT		,	HISTBOXPLOTLINEAR	,

				HISTBOXPLOTHUMAN	,	HISTBOXPLOTLINEARHUMAN	,
				HISTMBOXPLOTHUMAN	,	HISTMBOXPLOTLINEARHUMAN	,

				// jaccard

				HISTOVERLAP		,	HISTMOVERLAP		,
				HISTJACCARD		,	HISTMJACCARD		,
				HISTDICE		,	HISTMDICE		,
				HISTCOSINE		,	HISTMCOSINE
			>(pack);
		}
	};



} // namespace


