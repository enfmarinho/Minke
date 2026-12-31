#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <numeric>
#include <optional>
#include <span>
#include <string>
#include <variant>

#include "eval/nnue/arch.h"
#include "eval/nnue/simd.h"

// TODO: change this to std::expected when change to C++23
using Err = std::string;
template <typename T>
using Result = std::variant<T, Err>;

using namespace minke::nnue;
using RawNetworkData = std::array<uint8_t, sizeof(Network)>;
using RawNetwork = std::unique_ptr<RawNetworkData>;

constexpr std::array<size_t, PAIR_COUNT> activation_counts = {
    512068,  982602,  1606494, 1846115, 664065,  1054065, 795094,  464456,  1497899, 314618,  2523596, 5066702, 2078457,
    1610420, 486825,  828690,  1893168, 1228003, 3438995, 531674,  476557,  1068072, 1629739, 979443,  332655,  2636832,
    426679,  2132512, 568699,  873951,  1304830, 1298685, 312058,  384385,  582751,  1288502, 985745,  1143915, 927800,
    3605761, 598847,  243217,  2012595, 2258625, 563719,  243586,  1042067, 244558,  955359,  750521,  8401371, 1386480,
    1945983, 2960710, 2091972, 306878,  830395,  1705907, 730072,  702744,  535803,  576306,  179700,  326641,  845344,
    1705678, 685144,  988605,  908960,  2906572, 1277569, 1372668, 406159,  1372838, 1884851, 1649869, 1733331, 2867085,
    1206121, 199231,  364319,  514584,  3118970, 2074472, 1242312, 1116246, 1800266, 673222,  2167836, 653037,  1230700,
    1060711, 1349673, 1083957, 3198124, 1343458, 568271,  2140522, 659372,  370000,  1162254, 1241515, 1106640, 206590,
    1848171, 3948548, 2764538, 1568342, 3282938, 740042,  802236,  1571826, 292700,  529222,  1287111, 632525,  214255,
    697960,  1529338, 1161464, 1614095, 1087515, 1126292, 1308065, 378743,  2179187, 4066908, 985544,  419425,  452666,
    2138845, 597661,  705065,  1052976, 1604123, 3130998, 1058148, 283691,  3429207, 266828,  1534155, 939608,  3183658,
    592994,  1089377, 2079385, 1572800, 255770,  644785,  791682,  750114,  970417,  4413280, 1005506, 2115175, 597788,
    2641163, 3028817, 2538068, 1380218, 1949843, 1589494, 697540,  1455161, 1334436, 5641304, 360076,  1198262, 2646533,
    971582,  468763,  678751,  786821,  1372781, 953344,  966801,  608933,  2040299, 1884010, 1198067, 1375303, 652029,
    1991648, 676205,  2368003, 1163327, 618931,  126432,  711686,  219628,  932349,  1074818, 4127501, 1955163, 1276064,
    4495630, 939570,  855153,  2723490, 797582,  1113812, 622173,  886120,  343225,  521088,  271430,  2322252, 1668133,
    531699,  282727,  1384671, 1059234, 1407383, 2627698, 1850516, 1758969, 471870,  1202312, 2015453, 2074088, 627210,
    2497416, 322212,  2564423, 704034,  1018664, 2773076, 756888,  1512297, 2177009, 6911874, 2744758, 592125,  1472754,
    956646,  897629,  635005,  1855524, 2113371, 637069,  413165,  963134,  446870,  781594,  1179222, 1975369, 1495703,
    262228,  985820,  2889494, 1461281, 1335371, 1154219, 687775,  1065066, 1551541, 679077,  876497,  2122863, 737903,
    1180946, 1297677, 2011765, 352948,  1704698, 1609615, 680456,  2337877, 1165775, 865433,  870062,  1730200, 743386,
    1395404, 977758,  136058,  234873,  267639,  7710836, 1452815, 1146762, 1739286, 1936586, 375481,  1015568, 517665,
    494713,  2789581, 1390880, 8169275, 673582,  1214574, 2746979, 355942,  191185,  1156045, 1990461, 1474428, 1115216,
    1333449, 3521793, 539411,  1056464, 1242235, 1360764, 853061,  1807598, 920731,  2570418, 693866,  3261612, 1483863,
    3289914, 670384,  3233816, 427364,  1189097, 2105023, 1221895, 1355453, 870299,  711490,  2861662, 292791,  2618999,
    7560964, 877980,  2027544, 338112,  576464,  499544,  972485,  897039,  1044565, 778015,  1153929, 1389284, 2227023,
    178080,  455677,  1131645, 2070082, 1302258, 546487,  1309313, 2281187, 945459,  1087759, 1920752, 479769,  1253830,
    497105,  1953258, 959496,  7483449, 2013886, 1548523, 892532,  1420239, 1312785, 785019,  950597,  694007,  1827760,
    2662590, 1523821, 584413,  396604,  1047049, 160729,  625898,  616854,  2522274, 2213286, 1835151, 960550,  1786208,
    656536,  463412,  281809,  1989229, 247739,  597150,  440588};

std::array<uint16_t, L1_SIZE> build_permutation() {
    std::array<uint16_t, PAIR_COUNT> order;
    std::iota(order.begin(), order.end(), 0);

    std::stable_sort(order.begin(), order.end(),
                     [](uint16_t a, uint16_t b) { return activation_counts[a] > activation_counts[b]; });

    // perm_full[new_idx] = old_idx
    std::array<uint16_t, L1_SIZE> perm_full;
    for (size_t k = 0; k < PAIR_COUNT; ++k) {
        perm_full[k] = order[k];
        perm_full[k + PAIR_COUNT] = order[k] + PAIR_COUNT;
    }
    return perm_full;
}

std::unique_ptr<Network> transpose(const RawNetwork& raw_net) {
    std::unique_ptr<Network> net = std::make_unique_for_overwrite<Network>();
    const uint8_t* base_ptr = reinterpret_cast<const uint8_t*>(raw_net->data());

    // Copy threat FT weights
    std::memcpy(net->ft_threat_weights, base_ptr + offsetof(Network, ft_threat_weights),
                sizeof(net->ft_threat_weights));

    // Copy FT weights
    std::memcpy(net->ft_weights, base_ptr + offsetof(Network, ft_weights), sizeof(net->ft_weights));

    // Copy FT biases
    std::memcpy(net->ft_biases, base_ptr + offsetof(Network, ft_biases), sizeof(net->ft_biases));

    // Transform raw l1 weights, bullet output (transposed: (output_buckets * l2_size) x l1_size) into VNNI layout
    std::span<const int8_t> raw_l1w{reinterpret_cast<const int8_t*>(base_ptr + offsetof(Network, l1_weights)),
                                    sizeof(net->l1_weights) / sizeof(int8_t)};
    for (int l1_idx = 0; l1_idx < L1_SIZE; ++l1_idx) {
        for (int out_bucket_idx = 0; out_bucket_idx < OUTPUT_BUCKET_COUNT; ++out_bucket_idx) {
            for (int l2_idx = 0; l2_idx < L2_SIZE; ++l2_idx) {
                const int8_t w = raw_l1w[(out_bucket_idx * L2_SIZE + l2_idx) * L1_SIZE + l1_idx];
                net->l1_weights[out_bucket_idx][l1_idx / 4][l2_idx][l1_idx % 4] = w;
            }
        }
    }

    // Copy L1 biases
    std::span<const int32_t> raw_l1b{reinterpret_cast<const int32_t*>(base_ptr + offsetof(Network, l1_biases)),
                                     sizeof(net->l1_biases) / sizeof(int32_t)};
    for (int out_bucket_idx = 0; out_bucket_idx < OUTPUT_BUCKET_COUNT; ++out_bucket_idx) {
        for (int l2_idx = 0; l2_idx < L2_SIZE; ++l2_idx) {
            const int32_t b = raw_l1b[out_bucket_idx * L2_SIZE + l2_idx];
            net->l1_biases[out_bucket_idx][l2_idx] = b;
        }
    }

    // Transform raw l2 weights, bullet output (transposed: (output_buckets * l3_size) x l2_size)
    std::span<const int32_t> raw_l2w{reinterpret_cast<const int32_t*>(base_ptr + offsetof(Network, l2_weights)),
                                     sizeof(net->l2_weights) / sizeof(int32_t)};
    for (int l2_idx = 0; l2_idx < ACTUAL_L2_SIZE; ++l2_idx) {
        for (int out_bucket_idx = 0; out_bucket_idx < OUTPUT_BUCKET_COUNT; ++out_bucket_idx) {
            for (int l3_idx = 0; l3_idx < L3_SIZE; ++l3_idx) {
                const int32_t w = raw_l2w[(out_bucket_idx * L3_SIZE + l3_idx) * ACTUAL_L2_SIZE + l2_idx];
                net->l2_weights[out_bucket_idx][l2_idx][l3_idx] = w;
            }
        }
    }

    // L2 biases
    std::memcpy(net->l2_biases, base_ptr + offsetof(Network, l2_biases), sizeof(net->l2_biases));

    // Transform raw l3 weights, bullet output (transposed: output_buckets x l3_size)
    std::span<const int32_t> raw_l3w{reinterpret_cast<const int32_t*>(base_ptr + offsetof(Network, l3_weights)),
                                     sizeof(net->l3_weights) / sizeof(int32_t)};
    for (int l3_idx = 0; l3_idx < L3_SIZE; ++l3_idx) {
        for (int out_bucket_idx = 0; out_bucket_idx < OUTPUT_BUCKET_COUNT; ++out_bucket_idx) {
            const int32_t w = raw_l3w[out_bucket_idx * L3_SIZE + l3_idx];
            net->l3_weights[out_bucket_idx][l3_idx] = w;
        }
    }

    // L3 biases
    std::memcpy(net->l3_biases, base_ptr + offsetof(Network, l3_biases), sizeof(net->l3_biases));

    return net;
}

// Reorders the L1_SIZE ("neuron pair") dimension of a raw network so that
// pair-indices with similar (low) activation frequency land in the same 4-wide chunk. This
// increases the fraction of all-zero uint8 chunks that propagate_l1's SparseIterator can skip.
void repermute_for_sparsity(std::unique_ptr<Network>& net) {
    const auto perm_full = build_permutation();

    std::array<int16_t, L1_SIZE> tmp{};
    std::array<int8_t, L1_SIZE> threat_tmp{};

    // threat ft weights
    for (size_t f = 0; f < TI_PP_FEATURE_COUNT; ++f) {
        int8_t* row = net->ft_threat_weights + f * L1_SIZE;
        for (size_t new_idx = 0; new_idx < L1_SIZE; ++new_idx)
            threat_tmp[new_idx] = row[perm_full[new_idx]];
        std::memcpy(row, threat_tmp.data(), sizeof(threat_tmp));
    }

    // ft weights
    for (size_t f = 0; f < NUM_KING_BUCKETS * INPUT_LAYER_SIZE; ++f) {
        int16_t* row = net->ft_weights + f * L1_SIZE;
        for (size_t new_idx = 0; new_idx < L1_SIZE; ++new_idx)
            tmp[new_idx] = row[perm_full[new_idx]];
        std::memcpy(row, tmp.data(), sizeof(tmp));
    }

    // ft biases
    for (size_t new_idx = 0; new_idx < L1_SIZE; ++new_idx)
        tmp[new_idx] = net->ft_biases[perm_full[new_idx]];
    std::memcpy(net->ft_biases, tmp.data(), sizeof(tmp));

    // l1 weights
    int8_t old_l1w[OUTPUT_BUCKET_COUNT][L1_SIZE / 4][L2_SIZE][4]; // TODO put this on the heap
    std::memcpy(old_l1w, net->l1_weights, sizeof(net->l1_weights));
    for (int out_bucket_idx = 0; out_bucket_idx < OUTPUT_BUCKET_COUNT; ++out_bucket_idx) {
        for (int l1_chunk_idx = 0; l1_chunk_idx < L1_SIZE / 4; ++l1_chunk_idx) {
            for (int l2_idx = 0; l2_idx < L2_SIZE; ++l2_idx) {
                for (int l1_rem = 0; l1_rem < 4; ++l1_rem) {
                    const int new_full_idx = l1_chunk_idx * 4 + l1_rem;
                    const int old_full_idx = perm_full[new_full_idx];

                    net->l1_weights[out_bucket_idx][l1_chunk_idx][l2_idx][l1_rem] =
                        old_l1w[out_bucket_idx][old_full_idx / 4][l2_idx][old_full_idx % 4];
                }
            }
        }
    }
}

void permute_network_ft_params(std::unique_ptr<Network>& net) {
#ifdef USE_SIMD
    using namespace simd;

    // permutation for packus lane-crossing, necessary to avoid doing so in the network inference hot-path
    if constexpr (simd::PACKUS_LANE_COUNT > 1) {
        struct alignas(16) Chunk128 {
            std::array<int16_t, 8> data;
        };
        std::array<Chunk128, PACKUS_LANE_COUNT> temp;

        // Threat weights are int8, so each 8-neuron packus chunk is 8 bytes rather than 16.
        struct alignas(8) ThreatChunk {
            std::array<int8_t, 8> data;
        };
        std::array<ThreatChunk, PACKUS_LANE_COUNT> threat_temp;

        // Permute threat FT weights
        ThreatChunk* threat_weights_chunk = reinterpret_cast<ThreatChunk*>(net->ft_threat_weights);
        const std::size_t total_threat_weight_chunks = sizeof(net->ft_threat_weights) / sizeof(ThreatChunk);

        for (std::size_t i = 0; i < total_threat_weight_chunks; i += PACKUS_LANE_COUNT) {
            for (std::size_t j = 0; j < PACKUS_LANE_COUNT; ++j)
                threat_temp[j] = threat_weights_chunk[i + j];
            for (std::size_t j = 0; j < PACKUS_LANE_COUNT; ++j)
                threat_weights_chunk[i + j] = threat_temp[PACKUS_LANE_ORDER[j]];
        }

        // Permute FT weights
        Chunk128* weights_chunk = reinterpret_cast<Chunk128*>(net->ft_weights);
        const std::size_t total_weight_chunks = sizeof(net->ft_weights) / (sizeof(Chunk128));

        for (std::size_t i = 0; i < total_weight_chunks; i += PACKUS_LANE_COUNT) {
            for (std::size_t j = 0; j < PACKUS_LANE_COUNT; ++j)
                temp[j] = weights_chunk[i + j];
            for (std::size_t j = 0; j < PACKUS_LANE_COUNT; ++j)
                weights_chunk[i + j] = temp[PACKUS_LANE_ORDER[j]];
        }

        // Permute FT biases
        Chunk128* biases_chunk = reinterpret_cast<Chunk128*>(net->ft_biases);
        const std::size_t total_bias_chunks = sizeof(net->ft_biases) / (sizeof(Chunk128));

        for (std::size_t i = 0; i < total_bias_chunks; i += PACKUS_LANE_COUNT) {
            for (std::size_t j = 0; j < PACKUS_LANE_COUNT; ++j)
                temp[j] = biases_chunk[i + j];
            for (std::size_t j = 0; j < PACKUS_LANE_COUNT; ++j)
                biases_chunk[i + j] = temp[PACKUS_LANE_ORDER[j]];
        }
    }
#endif
}

Result<RawNetwork> read_in_raw_network(const std::string& in_path) {
    std::ifstream in_file(in_path, std::ios::binary);
    if (!in_file) {
        return "Failed to open input file: " + in_path;
    }

    size_t size = std::filesystem::file_size(in_path);
    if (size != sizeof(Network)) {
        return "Input file has an unexpected size.";
    }

    RawNetwork raw_net = std::make_unique_for_overwrite<RawNetworkData>();
    if (!in_file.read(reinterpret_cast<char*>(raw_net->data()), sizeof(RawNetworkData))) {
        return "Failed to read input file.";
    }

    return raw_net;
}

std::optional<std::string> write_out(const std::string& out_path, std::span<const uint8_t> bytes) {
    std::ofstream out_file(out_path, std::ios::binary);
    if (!out_file) {
        return "Failed to open output file: " + out_path;
    }

    out_file.write(reinterpret_cast<const char*>(bytes.data()), bytes.size_bytes());
    if (!out_file) {
        return "Failed to write output file.";
    }

    return std::nullopt;
}

int main(int argc, char* argv[]) {
    if (argc != 3) {
        std::cerr << "Usage: " << argv[0] << " <preprocessed_net.nnue> <processed_net.nnue>\n";
        return EXIT_FAILURE;
    }

    const std::string in_path = argv[1];
    auto raw_net_or_err = read_in_raw_network(in_path);

    // File read failed
    if (std::holds_alternative<Err>(raw_net_or_err)) {
        std::cerr << "Err: " << std::get<Err>(raw_net_or_err) << std::endl;
        return EXIT_FAILURE;
    }

    const auto& raw_net = std::get<RawNetwork>(raw_net_or_err);
    auto net = transpose(raw_net);
    repermute_for_sparsity(net);
    permute_network_ft_params(net);

    const std::string out_path = argv[2];
    std::span out_bytes{reinterpret_cast<const uint8_t*>(net.get()), sizeof(Network)};
    auto err_msg = write_out(out_path, out_bytes);

    // File write failed
    if (err_msg.has_value()) {
        std::cerr << err_msg.value() << std::endl;
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}
