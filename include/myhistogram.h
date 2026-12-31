#ifndef MY_HISTOGRAM_H_
#define MY_HISTOGRAM_H_

#include "stringtokenizer.h"
#include "mystring.h"
#include "myendian.h"
#include "staticvector.h"
#include "checkoverflow.h"

#include <cassert>
#include <cstdint>
#include <cinttypes>	// PRIi64
#include <cmath>

#include <algorithm>	// lower_bound
#include <type_traits>	// std::bool_constant
#include <array>

namespace my_histogram{

	namespace impl_{

		template<typename T>
		constexpr T incrBE(T a_, T b_){
			T const a = betoh(a_);
			T const b = betoh(b_);
			T const c = safe_overflow::incr(a, b);
			return htobe(c);
		}

		template<typename T>
		constexpr T incrBE(T a_){
			T const a = betoh(a_);
			T const b = 1;
			T const c = safe_overflow::incr(a, b);
			return htobe(c);
		}

		template<typename T>
		constexpr T decrBE(T a_, T b_){
			T const a = betoh(a_);
			T const b = betoh(b_);
			T const c = safe_overflow::decr(a, b);
			return htobe(c);
		}

		template<typename T>
		constexpr T decrBE(T a_){
			T const a = betoh(a_);
			T const b = 1;
			T const c = safe_overflow::decr(a, b);
			return htobe(c);
		}

	} // namespace impl_

	template<typename Child>
	struct HistogramBase{
		using value_type =  int64_t; // type of the values
		using count_type = uint64_t; // type of the counter

		constexpr static size_t MAX_BUCKETS = 0xFF;

		using CounterVector = StaticVector<const count_type *, MAX_BUCKETS>;

		constexpr static char DELIMITER = ',';

	public:
		[[nodiscard]]
		constexpr size_t size() const{
			return crpt_().size();
		}

		operator bool() const{
			return size();
		}

		[[nodiscard]]
		constexpr size_t bytes() const{
			return bytes(size());
		}

		[[nodiscard]]
		constexpr static size_t bytes(size_t size){
			return size * sizeof(count_type);
		}

		[[nodiscard]]
		constexpr auto getCount(const count_type *buckets) const{
			size_t sum = 0;

			for(size_t i = 0; i < size(); ++i)
				sum += betoh(buckets[i]);

			return sum;
		}

	public:
		constexpr void setBucket(count_type *buckets, size_t index, count_type value) const{
			buckets[index] = htobe(value);
		}

	public:
		constexpr auto operator()(const count_type *buckets, size_t index) const{
			return betoh(buckets[index]);
		}

	public:
		constexpr void clear(count_type *buckets) const{
			for(size_t i = 0; i < size(); ++i)
				buckets[i] = 0; // same as BE
		}

	public:
		constexpr void mergeCopy(count_type *buckets, const count_type *src) const{
			for(size_t i = 0; i < size(); ++i)
				buckets[i] = src[i]; // BE OK
		}

		constexpr void mergeAppend(count_type *buckets, const count_type *src) const{
			for(size_t i = 0; i < size(); ++i)
				buckets[i] = impl_::incrBE(buckets[i], src[i]);
		}

		template<typename IT>
		constexpr void mergeAppend(count_type *buckets, IT first, IT last) const{
			for(auto it = first; it != last; ++it)
				mergeAppend(buckets, *it);
		}

		template<typename IT>
		constexpr void merge(count_type *buckets, IT first, IT last) const{
			if (first == last)
				return clear(buckets);

			mergeCopy(buckets, *first);

			mergeAppend(buckets, std::next(first), last);
		}

	public:
		double jaccard(const count_type *A, const count_type *B) const{
			// sum(min(a, b))
			// --------------
			// sum(max(a, b))

			count_type intersect = 0;
			count_type unionn    = 0;

			for (size_t i = 0; i < size(); ++i){
				auto const a = betoh(A[i]);
				auto const b = betoh(B[i]);

				intersect += std::min(a, b);
				unionn    += std::max(a, b);
			}

			if (unionn == 0)
				return 0.0;

			auto const J = static_cast<double>(intersect) / static_cast<double>(unionn);

			return std::clamp(J, 0.00, 1.00);
		}

		double dice(const count_type *A, const count_type *B) const{
			// sum(min(a, b))
			// --------------
			// sum(a) + sum(b)

			auto const J = jaccard(A, B);

			return (2 * J) / (1 + J);
		}

		#if 0
		double dice(const count_type *A, const count_type *B) const{
			// sum(min(a, b))
			// --------------
			// sum(a) + sum(b)

			count_type intersect = 0;
			count_type sum       = 0;

			for (size_t i = 0; i < size(); ++i){
				auto const a = betoh(A[i]);
				auto const b = betoh(B[i]);

				intersect += std::min(a, b);
				sum       += a + b;
			}

			if (unionn == 0)
				return 0.0;

			auto const D = 2 * static_cast<double>(intersect) / static_cast<double>(sum);

			return std::clamp(D, 0.00, 1.00);
		}
		#endif

		double overlap(const count_type *A, const count_type *B) const{
			// sum(min(a, b))
			// -------------------
			// min(sum(a), sum(b))

			count_type sumA      = 0;
			count_type sumB      = 0;
			count_type intersect = 0;

			for (size_t i = 0; i < size(); ++i){
				auto const a = betoh(A[i]);
				auto const b = betoh(B[i]);

				sumA      += a;
				sumB      += b;
				intersect += std::min(a, b);
			}

			auto const minSumAB = std::min(sumA, sumB);

			if (minSumAB == 0)
				return 0.0;

			auto const O = static_cast<double>(intersect) / static_cast<double>(minSumAB);

			return std::clamp(O, 0.00, 1.00);
		}

		double cosine(const count_type *A, const count_type *B) const{
			// sum(a * b)
			// ----------------------------
			// sqrt(sum(a^2)) * sqrt(sum(b^2))

			double dot	= 0;
			double normA	= 0;
			double normB	= 0;

			for (size_t i = 0; i < size(); ++i){
				auto const a = static_cast<double>(betoh(A[i]));
				auto const b = static_cast<double>(betoh(B[i]));

				dot	+= a * b;
				normA	+= a * a;
				normB	+= b * b;
			}

			if (normA == 0 || normB == 0)
				return 0.0;

			auto const C = dot / (std::sqrt(normA) * std::sqrt(normB));

			return std::clamp(C, 0.0, 1.0);
		}

	protected:
		auto &crpt_(){
			return *static_cast<Child *>(this);
		}

		const auto &crpt_() const{
			return *static_cast<const Child *>(this);
		}
	};



	struct HistogramLite : HistogramBase<HistogramLite>{
		using Base = HistogramBase<HistogramLite>;

		HistogramLite(size_t size) : size_(size){}

		HistogramLite(std::string_view schema) : size_(sizeFromSchema__(schema)){}

		[[nodiscard]]
		constexpr size_t size() const{
			return size_;
		}

	private:
		constexpr static size_t sizeFromSchema__(std::string_view schema){
			if (schema.empty())
				return 1u;

			// 1,2,3 - these are 2 delimiters, 3 ranges + 1 overflow
			auto const size = static_cast<size_t>(std::count(schema.begin(), schema.end(), DELIMITER)) + 1u + 1u;

			return size <= MAX_BUCKETS ? size : 0u;
		}

	private:
		size_t size_;
	};



	struct Histogram : HistogramBase<Histogram>{
		using Base = HistogramBase<Histogram>;

		constexpr static size_t BufferSize = sizeof(count_type) * MAX_BUCKETS;

		using SchemaVector  = StaticVector<value_type, MAX_BUCKETS>;

		Histogram(std::string_view schema) : schema_(parseSchema__(schema)){}

		[[nodiscard]]
		constexpr size_t size() const{
			return schema_.size();
		}

		operator bool() const{
			return !schema_.empty();
		}

		using Base::operator();

		template<bool B = true>
		void operator()(count_type *buckets, value_type item, std::bool_constant<B>) const{
			auto const index = findBucketIndex_(item);

			if constexpr(B){
				buckets[index] = impl_::incrBE(buckets[index]);
			}else{
				buckets[index] = impl_::decrBE(buckets[index]);
			}
		}

		[[nodiscard]]
		auto get(const count_type *buckets, size_t barMaxWidth, bool utf8 = false) const{
			(void) utf8;

			struct Row{
				size_t			id		;
				value_type			label		;
				count_type			value		;
				double			pct		;
				double			pctCumulative	;
				size_t			bars		;
			};

			using RowVector = StaticVector<Row, MAX_BUCKETS>;

			struct Result{
				size_t		total;
				RowVector	events;
			};

			Result result;

			result.total = getCount(buckets);

			if (result.total == 0){
				for(size_t i = 0; i < size(); ++i){
					result.events.emplace_back(Row{
						i		,
						schema_[i]	,
						0		,
						0		,
						0		,
						0
					});
				}

				return result;
			}

			double const totalF = static_cast<double>(result.total);

			uint64_t cumulative = 0;

			for(size_t i = 0; i < size(); ++i){
				auto const value = betoh(buckets[i]);

				cumulative += value;

				auto const pct           = static_cast<double>(value     ) / totalF * 100;
				auto const pctCumulative = static_cast<double>(cumulative) / totalF * 100;

				size_t bars = 0;

				if (barMaxWidth > 0 && value > 0){
					bars = static_cast<size_t>(static_cast<double>(value) / totalF * static_cast<double>(barMaxWidth));
					if (bars == 0)
						bars = 1; // if zero -> single *
				}

				result.events.emplace_back(Row{
					i		,
					schema_[i]	,
					value		,
					pct		,
					pctCumulative	,
					bars
				});
			}

			return result;
		}

		template<bool Interpolate>
		[[nodiscard]]
		double getPercentile(const count_type *buckets, double const percentile) const{
			auto const total = getCount(buckets);

			if (total == 0 || size() == 0)
				return 0.0;

			assert(percentile >= 0.0 && percentile <= 1.0);

			auto const targetCount = static_cast<double>(total) * percentile;

			double cumulative = 0.0;

			for (size_t i = 0; i < size(); ++i){
				auto const val = static_cast<double>(betoh(buckets[i]));

				// speed up, but also fix the case, when percentile == 0.0
				if (val == 0.0)
					continue;

				if (cumulative + val >= targetCount){
					// check for overflow bucket:
					if (i == size() - 1)
						return i > 0 ? static_cast<double>(schema_[i - 1]) : 0.0;

					if constexpr(Interpolate){
						auto const lower = i > 0 ? static_cast<double>(schema_[i - 1]) : 0.0;
						auto const upper =         static_cast<double>(schema_[i - 0]);

						if (val == 0.0)
							return lower;

						auto const rankInBucket = targetCount  - cumulative;
						auto const fraction     = rankInBucket / val;

						return lower + fraction * (upper - lower);
					}else{
						return static_cast<double>(schema_[i]);
					}
				}

				cumulative += val;
			}

			return size() > 1 ? static_cast<double>(schema_[size() - 2]) : 0.0;
		}

		[[nodiscard]]
		constexpr auto getMean(const count_type *buckets) const{
			auto const size = this->size();

			if (size == 0)
				return 0.0;

			double sum	= 0.0;
			double total	= 0.0;

			// normal buckets
			for (size_t i = 0; i < size - 1; ++i){
				auto const value = static_cast<double>(betoh(buckets[i]));

				sum	+= value * static_cast<double>(schema_[i]);
				total	+= value;
			}

			// overflow bucket
			if (size > 1){
				auto const value = static_cast<double>(betoh(buckets[size - 1]));

				sum	+= value * static_cast<double>(schema_[size - 2]);
				total	+= value;
			}

			return total > 0.0 ? sum / total : 0.0;
		}

	public:
		void print(const count_type *buckets) const{
			for(size_t i = 0; i < size(); ++i){
				if (i == size() - 1)
					printf("%3zu %8s %8" PRIu64 "\n",		i, "inf",	betoh(buckets[i]));
				else
					printf("%3zu %8" PRIi64 " %8" PRIu64 "\n",	i, schema_[i],	betoh(buckets[i]));
			}
		}

	private:
		[[nodiscard]]
		constexpr size_t findBucketIndex_(value_type item) const{
			auto it = std::lower_bound(std::begin(schema_), std::end(schema_), item);

			return static_cast<size_t>(std::distance(std::begin(schema_), it));
		}

		[[nodiscard]]
		static SchemaVector parseSchema__(std::string_view schema){
			SchemaVector ranges;

			StringTokenizer tokenizer{ schema, DELIMITER };

			auto prev = std::numeric_limits<value_type>::min();

			for(std::string_view token : tokenizer){
				auto const rng = from_string<value_type>(token);

				if (rng <= prev){
					ranges.clear();
					return ranges;
				}

				if (ranges.full()){
					ranges.clear();
					return ranges;
				}

				prev = rng;

				ranges.push_back(rng);
			}

			if (ranges.full()){
				ranges.clear();
				return ranges;
			}

			// overflow bucket
			ranges.push_back(
				std::numeric_limits<value_type>::max()
			);

			return ranges;
		}

	private:
		SchemaVector	schema_;
	};



} // namespace my_histogram

#endif

