#include "litebird/render/Av1CdfTables.hpp"

#include <cstddef>
#include <cstring>

namespace litebird {
namespace {

// Values transcribed from AOMedia AV1 Bitstream & Decoding Process v1.0.0
// Errata 1, §10 "Additional tables" (tag v1.0.0-errata1, commit
// 4f2ff41559ab4ac241d1957a17e1f1c2814e26d2). No implementation-specific CDF
// tables are used here. Each row contains cumulative Q15 thresholds, the
// terminal 32768 threshold, and its mutable adaptation counter (initially 0).

constexpr std::array<uint8_t, 13> kIntraModeContext{{
    0, 1, 2, 3, 4, 4, 4, 4, 3, 0, 1, 2, 0
}};
constexpr std::array<uint8_t, 22> kSizeGroup{{
    0, 0, 0, 1, 1, 1, 2, 2, 2, 3, 3,
    3, 3, 3, 3, 3, 0, 0, 1, 1, 2, 2
}};

constexpr uint16_t kDefaultIntraFrameYModeCdf[5][5][14] =
{
    {
        { 15588, 17027, 19338, 20218, 20682, 21110, 21825, 23244, 24189, 28165, 29093, 30466, 32768, 0 },
        { 12016, 18066, 19516, 20303, 20719, 21444, 21888, 23032, 24434, 28658, 30172, 31409, 32768, 0 },
        { 10052, 10771, 22296, 22788, 23055, 23239, 24133, 25620, 26160, 29336, 29929, 31567, 32768, 0 },
        { 14091, 15406, 16442, 18808, 19136, 19546, 19998, 22096, 24746, 29585, 30958, 32462, 32768, 0 },
        { 12122, 13265, 15603, 16501, 18609, 20033, 22391, 25583, 26437, 30261, 31073, 32475, 32768, 0 }
    },
    {
        { 10023, 19585, 20848, 21440, 21832, 22760, 23089, 24023, 25381, 29014, 30482, 31436, 32768, 0 },
        { 5983, 24099, 24560, 24886, 25066, 25795, 25913, 26423, 27610, 29905, 31276, 31794, 32768, 0 },
        { 7444, 12781, 20177, 20728, 21077, 21607, 22170, 23405, 24469, 27915, 29090, 30492, 32768, 0 },
        { 8537, 14689, 15432, 17087, 17408, 18172, 18408, 19825, 24649, 29153, 31096, 32210, 32768, 0 },
        { 7543, 14231, 15496, 16195, 17905, 20717, 21984, 24516, 26001, 29675, 30981, 31994, 32768, 0 }
    },
    {
        { 12613, 13591, 21383, 22004, 22312, 22577, 23401, 25055, 25729, 29538, 30305, 32077, 32768, 0 },
        { 9687, 13470, 18506, 19230, 19604, 20147, 20695, 22062, 23219, 27743, 29211, 30907, 32768, 0 },
        { 6183, 6505, 26024, 26252, 26366, 26434, 27082, 28354, 28555, 30467, 30794, 32086, 32768, 0 },
        { 10718, 11734, 14954, 17224, 17565, 17924, 18561, 21523, 23878, 28975, 30287, 32252, 32768, 0 },
        { 9194, 9858, 16501, 17263, 18424, 19171, 21563, 25961, 26561, 30072, 30737, 32463, 32768, 0 }
    },
    {
        { 12602, 14399, 15488, 18381, 18778, 19315, 19724, 21419, 25060, 29696, 30917, 32409, 32768, 0 },
        { 8203, 13821, 14524, 17105, 17439, 18131, 18404, 19468, 25225, 29485, 31158, 32342, 32768, 0 },
        { 8451, 9731, 15004, 17643, 18012, 18425, 19070, 21538, 24605, 29118, 30078, 32018, 32768, 0 },
        { 7714, 9048, 9516, 16667, 16817, 16994, 17153, 18767, 26743, 30389, 31536, 32528, 32768, 0 },
        { 8843, 10280, 11496, 15317, 16652, 17943, 19108, 22718, 25769, 29953, 30983, 32485, 32768, 0 }
    },
    {
        { 12578, 13671, 15979, 16834, 19075, 20913, 22989, 25449, 26219, 30214, 31150, 32477, 32768, 0 },
        { 9563, 13626, 15080, 15892, 17756, 20863, 22207, 24236, 25380, 29653, 31143, 32277, 32768, 0 },
        { 8356, 8901, 17616, 18256, 19350, 20106, 22598, 25947, 26466, 29900, 30523, 32261, 32768, 0 },
        { 10835, 11815, 13124, 16042, 17018, 18039, 18947, 22753, 24615, 29489, 30883, 32482, 32768, 0 },
        { 7618, 8288, 9859, 10509, 15386, 18657, 22903, 28776, 29180, 31355, 31802, 32593, 32768, 0 }
    }
};

constexpr uint16_t kDefaultYModeCdf[4][14] =
{
    { 22801, 23489, 24293, 24756, 25601, 26123, 26606, 27418, 27945, 29228, 29685, 30349, 32768, 0 },
    { 18673, 19845, 22631, 23318, 23950, 24649, 25527, 27364, 28152, 29701, 29984, 30852, 32768, 0 },
    { 19770, 20979, 23396, 23939, 24241, 24654, 25136, 27073, 27830, 29360, 29730, 30659, 32768, 0 },
    { 20155, 21301, 22838, 23178, 23261, 23533, 23703, 24804, 25352, 26575, 27016, 28049, 32768, 0 }
};

constexpr uint16_t kDefaultUvModeCflNotAllowedCdf[13][14] =
{
    { 22631, 24152, 25378, 25661, 25986, 26520, 27055, 27923, 28244, 30059, 30941, 31961, 32768, 0 },
    { 9513, 26881, 26973, 27046, 27118, 27664, 27739, 27824, 28359, 29505, 29800, 31796, 32768, 0 },
    { 9845, 9915, 28663, 28704, 28757, 28780, 29198, 29822, 29854, 30764, 31777, 32029, 32768, 0 },
    { 13639, 13897, 14171, 25331, 25606, 25727, 25953, 27148, 28577, 30612, 31355, 32493, 32768, 0 },
    { 9764, 9835, 9930, 9954, 25386, 27053, 27958, 28148, 28243, 31101, 31744, 32363, 32768, 0 },
    { 11825, 13589, 13677, 13720, 15048, 29213, 29301, 29458, 29711, 31161, 31441, 32550, 32768, 0 },
    { 14175, 14399, 16608, 16821, 17718, 17775, 28551, 30200, 30245, 31837, 32342, 32667, 32768, 0 },
    { 12885, 13038, 14978, 15590, 15673, 15748, 16176, 29128, 29267, 30643, 31961, 32461, 32768, 0 },
    { 12026, 13661, 13874, 15305, 15490, 15726, 15995, 16273, 28443, 30388, 30767, 32416, 32768, 0 },
    { 19052, 19840, 20579, 20916, 21150, 21467, 21885, 22719, 23174, 28861, 30379, 32175, 32768, 0 },
    { 18627, 19649, 20974, 21219, 21492, 21816, 22199, 23119, 23527, 27053, 31397, 32148, 32768, 0 },
    { 17026, 19004, 19997, 20339, 20586, 21103, 21349, 21907, 22482, 25896, 26541, 31819, 32768, 0 },
    { 12124, 13759, 14959, 14992, 15007, 15051, 15078, 15166, 15255, 15753, 16039, 16606, 32768, 0 }
};

constexpr uint16_t kDefaultUvModeCflAllowedCdf[13][15] =
{
    { 10407, 11208, 12900, 13181, 13823, 14175, 14899, 15656, 15986, 20086, 20995, 22455, 24212, 32768, 0 },
    { 4532, 19780, 20057, 20215, 20428, 21071, 21199, 21451, 22099, 24228, 24693, 27032, 29472, 32768, 0 },
    { 5273, 5379, 20177, 20270, 20385, 20439, 20949, 21695, 21774, 23138, 24256, 24703, 26679, 32768, 0 },
    { 6740, 7167, 7662, 14152, 14536, 14785, 15034, 16741, 18371, 21520, 22206, 23389, 24182, 32768, 0 },
    { 4987, 5368, 5928, 6068, 19114, 20315, 21857, 22253, 22411, 24911, 25380, 26027, 26376, 32768, 0 },
    { 5370, 6889, 7247, 7393, 9498, 21114, 21402, 21753, 21981, 24780, 25386, 26517, 27176, 32768, 0 },
    { 4816, 4961, 7204, 7326, 8765, 8930, 20169, 20682, 20803, 23188, 23763, 24455, 24940, 32768, 0 },
    { 6608, 6740, 8529, 9049, 9257, 9356, 9735, 18827, 19059, 22336, 23204, 23964, 24793, 32768, 0 },
    { 5998, 7419, 7781, 8933, 9255, 9549, 9753, 10417, 18898, 22494, 23139, 24764, 25989, 32768, 0 },
    { 10660, 11298, 12550, 12957, 13322, 13624, 14040, 15004, 15534, 20714, 21789, 23443, 24861, 32768, 0 },
    { 10522, 11530, 12552, 12963, 13378, 13779, 14245, 15235, 15902, 20102, 22696, 23774, 25838, 32768, 0 },
    { 10099, 10691, 12639, 13049, 13386, 13665, 14125, 15163, 15636, 19676, 20474, 23519, 25208, 32768, 0 },
    { 3144, 5087, 7382, 7504, 7593, 7690, 7801, 8064, 8232, 9248, 9875, 10521, 29048, 32768, 0 }
};

constexpr uint16_t kDefaultAngleDeltaCdf[8][8] =
{
    { 2180, 5032, 7567, 22776, 26989, 30217, 32768, 0 },
    { 2301, 5608, 8801, 23487, 26974, 30330, 32768, 0 },
    { 3780, 11018, 13699, 19354, 23083, 31286, 32768, 0 },
    { 4581, 11226, 15147, 17138, 21834, 28397, 32768, 0 },
    { 1737, 10927, 14509, 19588, 22745, 28823, 32768, 0 },
    { 2664, 10176, 12485, 17650, 21600, 30495, 32768, 0 },
    { 2240, 11096, 15453, 20341, 22561, 28917, 32768, 0 },
    { 3605, 10428, 12459, 17676, 21244, 30655, 32768, 0 }
};

constexpr uint16_t kDefaultIntrabcCdf[3] =
{ 30531, 32768, 0 };

constexpr uint16_t kDefaultPartitionW8Cdf[4][5] =
{
    { 19132, 25510, 30392, 32768, 0 },
    { 13928, 19855, 28540, 32768, 0 },
    { 12522, 23679, 28629, 32768, 0 },
    { 9896, 18783, 25853, 32768, 0 }
};

constexpr uint16_t kDefaultPartitionW16Cdf[4][11] =
{
    { 15597, 20929, 24571, 26706, 27664, 28821, 29601, 30571, 31902, 32768, 0 },
    { 7925, 11043, 16785, 22470, 23971, 25043, 26651, 28701, 29834, 32768, 0 },
    { 5414, 13269, 15111, 20488, 22360, 24500, 25537, 26336, 32117, 32768, 0 },
    { 2662, 6362, 8614, 20860, 23053, 24778, 26436, 27829, 31171, 32768, 0 }
};

constexpr uint16_t kDefaultPartitionW32Cdf[4][11] =
{
    { 18462, 20920, 23124, 27647, 28227, 29049, 29519, 30178, 31544, 32768, 0 },
    { 7689, 9060, 12056, 24992, 25660, 26182, 26951, 28041, 29052, 32768, 0 },
    { 6015, 9009, 10062, 24544, 25409, 26545, 27071, 27526, 32047, 32768, 0 },
    { 1394, 2208, 2796, 28614, 29061, 29466, 29840, 30185, 31899, 32768, 0 }
};

constexpr uint16_t kDefaultPartitionW64Cdf[4][11] =
{
    { 20137, 21547, 23078, 29566, 29837, 30261, 30524, 30892, 31724, 32768, 0 },
    { 6732, 7490, 9497, 27944, 28250, 28515, 28969, 29630, 30104, 32768, 0 },
    { 5945, 7663, 8348, 28683, 29117, 29749, 30064, 30298, 32238, 32768, 0 },
    { 870, 1212, 1487, 31198, 31394, 31574, 31743, 31881, 32332, 32768, 0 }
};

constexpr uint16_t kDefaultPartitionW128Cdf[4][9] =
{
    { 27899, 28219, 28529, 32484, 32539, 32619, 32639, 32768, 0 },
    { 6607, 6990, 8268, 32060, 32219, 32338, 32371, 32768, 0 },
    { 5429, 6676, 7122, 32027, 32227, 32531, 32582, 32768, 0 },
    { 711, 966, 1172, 32448, 32538, 32617, 32664, 32768, 0 }
};

constexpr uint16_t kDefaultSkipCdf[3][3] =
{
    { 31671, 32768, 0 },
    { 16515, 32768, 0 },
    { 4576, 32768, 0 }
};

constexpr uint16_t kDefaultTx8x8Cdf[3][3] =
{
    { 19968, 32768, 0 },
    { 19968, 32768, 0 },
    { 24320, 32768, 0 }
};

constexpr uint16_t kDefaultTx16x16Cdf[3][4] =
{
    { 12272, 30172, 32768, 0 },
    { 12272, 30172, 32768, 0 },
    { 18677, 30848, 32768, 0 }
};

constexpr uint16_t kDefaultTx32x32Cdf[3][4] =
{
    { 12986, 15180, 32768, 0 },
    { 12986, 15180, 32768, 0 },
    { 24302, 25602, 32768, 0 }
};

constexpr uint16_t kDefaultTx64x64Cdf[3][4] =
{
    { 5782, 11475, 32768, 0 },
    { 5782, 11475, 32768, 0 },
    { 16803, 22759, 32768, 0 }
};

constexpr uint16_t kDefaultFilterIntraModeCdf[6] =
{ 8949, 12776, 17211, 29558, 32768, 0 };

constexpr uint16_t kDefaultFilterIntraCdf[22][3] =
{
    { 4621, 32768, 0 },
    { 6743, 32768, 0 },
    { 5893, 32768, 0 },
    { 7866, 32768, 0 },
    { 12551, 32768, 0 },
    { 9394, 32768, 0 },
    { 12408, 32768, 0 },
    { 14301, 32768, 0 },
    { 12756, 32768, 0 },
    { 22343, 32768, 0 },
    { 16384, 32768, 0 },
    { 16384, 32768, 0 },
    { 16384, 32768, 0 },
    { 16384, 32768, 0 },
    { 16384, 32768, 0 },
    { 16384, 32768, 0 },
    { 12770, 32768, 0 },
    { 10368, 32768, 0 },
    { 20229, 32768, 0 },
    { 18101, 32768, 0 },
    { 16384, 32768, 0 },
    { 16384, 32768, 0 }
};

constexpr uint16_t kDefaultTxbSkipCdf[4][5][13][3] =
{
    {
        {
            { 31849, 32768, 0 },
            { 5892, 32768, 0 },
            { 12112, 32768, 0 },
            { 21935, 32768, 0 },
            { 20289, 32768, 0 },
            { 27473, 32768, 0 },
            { 32487, 32768, 0 },
            { 7654, 32768, 0 },
            { 19473, 32768, 0 },
            { 29984, 32768, 0 },
            { 9961, 32768, 0 },
            { 30242, 32768, 0 },
            { 32117, 32768, 0 }
        },
        {
            { 31548, 32768, 0 },
            { 1549, 32768, 0 },
            { 10130, 32768, 0 },
            { 16656, 32768, 0 },
            { 18591, 32768, 0 },
            { 26308, 32768, 0 },
            { 32537, 32768, 0 },
            { 5403, 32768, 0 },
            { 18096, 32768, 0 },
            { 30003, 32768, 0 },
            { 16384, 32768, 0 },
            { 16384, 32768, 0 },
            { 16384, 32768, 0 }
        },
        {
            { 29957, 32768, 0 },
            { 5391, 32768, 0 },
            { 18039, 32768, 0 },
            { 23566, 32768, 0 },
            { 22431, 32768, 0 },
            { 25822, 32768, 0 },
            { 32197, 32768, 0 },
            { 3778, 32768, 0 },
            { 15336, 32768, 0 },
            { 28981, 32768, 0 },
            { 16384, 32768, 0 },
            { 16384, 32768, 0 },
            { 16384, 32768, 0 }
        },
        {
            { 17920, 32768, 0 },
            { 1818, 32768, 0 },
            { 7282, 32768, 0 },
            { 25273, 32768, 0 },
            { 10923, 32768, 0 },
            { 31554, 32768, 0 },
            { 32624, 32768, 0 },
            { 1366, 32768, 0 },
            { 15628, 32768, 0 },
            { 30462, 32768, 0 },
            { 146, 32768, 0 },
            { 5132, 32768, 0 },
            { 31657, 32768, 0 }
        },
        {
            { 6308, 32768, 0 },
            { 117, 32768, 0 },
            { 1638, 32768, 0 },
            { 2161, 32768, 0 },
            { 16384, 32768, 0 },
            { 10923, 32768, 0 },
            { 30247, 32768, 0 },
            { 16384, 32768, 0 },
            { 16384, 32768, 0 },
            { 16384, 32768, 0 },
            { 16384, 32768, 0 },
            { 16384, 32768, 0 },
            { 16384, 32768, 0 }
        }
    },
    {
        {
            { 30371, 32768, 0 },
            { 7570, 32768, 0 },
            { 13155, 32768, 0 },
            { 20751, 32768, 0 },
            { 20969, 32768, 0 },
            { 27067, 32768, 0 },
            { 32013, 32768, 0 },
            { 5495, 32768, 0 },
            { 17942, 32768, 0 },
            { 28280, 32768, 0 },
            { 16384, 32768, 0 },
            { 16384, 32768, 0 },
            { 16384, 32768, 0 }
        },
        {
            { 31782, 32768, 0 },
            { 1836, 32768, 0 },
            { 10689, 32768, 0 },
            { 17604, 32768, 0 },
            { 21622, 32768, 0 },
            { 27518, 32768, 0 },
            { 32399, 32768, 0 },
            { 4419, 32768, 0 },
            { 16294, 32768, 0 },
            { 28345, 32768, 0 },
            { 16384, 32768, 0 },
            { 16384, 32768, 0 },
            { 16384, 32768, 0 }
        },
        {
            { 31901, 32768, 0 },
            { 10311, 32768, 0 },
            { 18047, 32768, 0 },
            { 24806, 32768, 0 },
            { 23288, 32768, 0 },
            { 27914, 32768, 0 },
            { 32296, 32768, 0 },
            { 4215, 32768, 0 },
            { 15756, 32768, 0 },
            { 28341, 32768, 0 },
            { 16384, 32768, 0 },
            { 16384, 32768, 0 },
            { 16384, 32768, 0 }
        },
        {
            { 26726, 32768, 0 },
            { 1045, 32768, 0 },
            { 11703, 32768, 0 },
            { 20590, 32768, 0 },
            { 18554, 32768, 0 },
            { 25970, 32768, 0 },
            { 31938, 32768, 0 },
            { 5583, 32768, 0 },
            { 21313, 32768, 0 },
            { 29390, 32768, 0 },
            { 641, 32768, 0 },
            { 22265, 32768, 0 },
            { 31452, 32768, 0 }
        },
        {
            { 26584, 32768, 0 },
            { 188, 32768, 0 },
            { 8847, 32768, 0 },
            { 24519, 32768, 0 },
            { 22938, 32768, 0 },
            { 30583, 32768, 0 },
            { 32608, 32768, 0 },
            { 16384, 32768, 0 },
            { 16384, 32768, 0 },
            { 16384, 32768, 0 },
            { 16384, 32768, 0 },
            { 16384, 32768, 0 },
            { 16384, 32768, 0 }
        }
    },
    {
        {
            { 29614, 32768, 0 },
            { 9068, 32768, 0 },
            { 12924, 32768, 0 },
            { 19538, 32768, 0 },
            { 17737, 32768, 0 },
            { 24619, 32768, 0 },
            { 30642, 32768, 0 },
            { 4119, 32768, 0 },
            { 16026, 32768, 0 },
            { 25657, 32768, 0 },
            { 16384, 32768, 0 },
            { 16384, 32768, 0 },
            { 16384, 32768, 0 }
        },
        {
            { 31957, 32768, 0 },
            { 3230, 32768, 0 },
            { 11153, 32768, 0 },
            { 18123, 32768, 0 },
            { 20143, 32768, 0 },
            { 26536, 32768, 0 },
            { 31986, 32768, 0 },
            { 3050, 32768, 0 },
            { 14603, 32768, 0 },
            { 25155, 32768, 0 },
            { 16384, 32768, 0 },
            { 16384, 32768, 0 },
            { 16384, 32768, 0 }
        },
        {
            { 32363, 32768, 0 },
            { 10692, 32768, 0 },
            { 19090, 32768, 0 },
            { 24357, 32768, 0 },
            { 24442, 32768, 0 },
            { 28312, 32768, 0 },
            { 32169, 32768, 0 },
            { 3648, 32768, 0 },
            { 15690, 32768, 0 },
            { 26815, 32768, 0 },
            { 16384, 32768, 0 },
            { 16384, 32768, 0 },
            { 16384, 32768, 0 }
        },
        {
            { 30669, 32768, 0 },
            { 3832, 32768, 0 },
            { 11663, 32768, 0 },
            { 18889, 32768, 0 },
            { 19782, 32768, 0 },
            { 23313, 32768, 0 },
            { 31330, 32768, 0 },
            { 5124, 32768, 0 },
            { 18719, 32768, 0 },
            { 28468, 32768, 0 },
            { 3082, 32768, 0 },
            { 20982, 32768, 0 },
            { 29443, 32768, 0 }
        },
        {
            { 28573, 32768, 0 },
            { 3183, 32768, 0 },
            { 17802, 32768, 0 },
            { 25977, 32768, 0 },
            { 26677, 32768, 0 },
            { 27832, 32768, 0 },
            { 32387, 32768, 0 },
            { 16384, 32768, 0 },
            { 16384, 32768, 0 },
            { 16384, 32768, 0 },
            { 16384, 32768, 0 },
            { 16384, 32768, 0 },
            { 16384, 32768, 0 }
        }
    },
    {
        {
            { 26887, 32768, 0 },
            { 6729, 32768, 0 },
            { 10361, 32768, 0 },
            { 17442, 32768, 0 },
            { 15045, 32768, 0 },
            { 22478, 32768, 0 },
            { 29072, 32768, 0 },
            { 2713, 32768, 0 },
            { 11861, 32768, 0 },
            { 20773, 32768, 0 },
            { 16384, 32768, 0 },
            { 16384, 32768, 0 },
            { 16384, 32768, 0 }
        },
        {
            { 31903, 32768, 0 },
            { 2044, 32768, 0 },
            { 7528, 32768, 0 },
            { 14618, 32768, 0 },
            { 16182, 32768, 0 },
            { 24168, 32768, 0 },
            { 31037, 32768, 0 },
            { 2786, 32768, 0 },
            { 11194, 32768, 0 },
            { 20155, 32768, 0 },
            { 16384, 32768, 0 },
            { 16384, 32768, 0 },
            { 16384, 32768, 0 }
        },
        {
            { 32510, 32768, 0 },
            { 8430, 32768, 0 },
            { 17318, 32768, 0 },
            { 24154, 32768, 0 },
            { 23674, 32768, 0 },
            { 28789, 32768, 0 },
            { 32139, 32768, 0 },
            { 3440, 32768, 0 },
            { 13117, 32768, 0 },
            { 22702, 32768, 0 },
            { 16384, 32768, 0 },
            { 16384, 32768, 0 },
            { 16384, 32768, 0 }
        },
        {
            { 31671, 32768, 0 },
            { 2056, 32768, 0 },
            { 11746, 32768, 0 },
            { 16852, 32768, 0 },
            { 18635, 32768, 0 },
            { 24715, 32768, 0 },
            { 31484, 32768, 0 },
            { 4656, 32768, 0 },
            { 16074, 32768, 0 },
            { 24704, 32768, 0 },
            { 1806, 32768, 0 },
            { 14645, 32768, 0 },
            { 25336, 32768, 0 }
        },
        {
            { 31539, 32768, 0 },
            { 8433, 32768, 0 },
            { 20576, 32768, 0 },
            { 27904, 32768, 0 },
            { 27852, 32768, 0 },
            { 30026, 32768, 0 },
            { 32441, 32768, 0 },
            { 16384, 32768, 0 },
            { 16384, 32768, 0 },
            { 16384, 32768, 0 },
            { 16384, 32768, 0 },
            { 16384, 32768, 0 },
            { 16384, 32768, 0 }
        }
    }
};

// AV1 v1.0.0 Errata 1 §10 coefficient tables, q-context 0 only (base_q_idx
// <= 20 covers lossless, where the sole transform is 4x4 with txSzCtx 0 and
// the DCT_DCT scan). The rows cover every context the 4x4 luma 2D coefficient
// scan can reach.
constexpr uint16_t kDefaultEobPt16Luma2d[6] = {
    840, 1039, 1980, 4895, 32768, 0
};
constexpr uint16_t kDefaultDcSignLuma[3][3] = {
    { 16000, 32768, 0 }, // 128 * 125
    { 13056, 32768, 0 }, // 128 * 102
    { 18816, 32768, 0 }  // 128 * 147
};
constexpr uint16_t kDefaultCoeffBaseEob4x4Luma[4][4] = {
    { 17837, 29055, 32768, 0 },
    { 29600, 31446, 32768, 0 },
    { 30844, 31878, 32768, 0 },
    { 24926, 28948, 32768, 0 }
};
// Default_Eob_Extra_Cdf[0][0][0][0..2] (q-context 0, txSzCtx 0 = TX_4X4, luma)
constexpr uint16_t kDefaultEobExtra4x4Luma[3][3] = {
    { 16961, 32768, 0 },
    { 17223, 32768, 0 },
    { 7621, 32768, 0 }
};
// Default_Coeff_Base_Cdf[0][0][0][0..25] (q-context 0, txSzCtx 0 = TX_4X4, luma, 2D contexts)
constexpr uint16_t kDefaultCoeffBase4x4Luma[26][5] = {
    { 4034, 8930, 12727, 32768, 0 },
    { 18082, 29741, 31877, 32768, 0 },
    { 12596, 26124, 30493, 32768, 0 },
    { 9446, 21118, 27005, 32768, 0 },
    { 6308, 15141, 21279, 32768, 0 },
    { 2463, 6357, 9783, 32768, 0 },
    { 20667, 30546, 31929, 32768, 0 },
    { 13043, 26123, 30134, 32768, 0 },
    { 8151, 18757, 24778, 32768, 0 },
    { 5255, 12839, 18632, 32768, 0 },
    { 2820, 7206, 11161, 32768, 0 },
    { 8192, 16384, 24576, 32768, 0 },
    { 8192, 16384, 24576, 32768, 0 },
    { 8192, 16384, 24576, 32768, 0 },
    { 8192, 16384, 24576, 32768, 0 },
    { 8192, 16384, 24576, 32768, 0 },
    { 8192, 16384, 24576, 32768, 0 },
    { 8192, 16384, 24576, 32768, 0 },
    { 8192, 16384, 24576, 32768, 0 },
    { 8192, 16384, 24576, 32768, 0 },
    { 8192, 16384, 24576, 32768, 0 },
    { 15736, 27553, 30604, 32768, 0 },
    { 11210, 23794, 28787, 32768, 0 },
    { 5947, 13874, 19701, 32768, 0 },
    { 4215, 9323, 13891, 32768, 0 },
    { 2833, 6462, 10059, 32768, 0 }
};
// Default_Coeff_Br_Cdf[0][0][0][0..20] (q-context 0, txSzCtx 0 = TX_4X4, luma)
constexpr uint16_t kDefaultCoeffBr4x4Luma[21][5] = {
    { 14298, 20718, 24174, 32768, 0 },
    { 12536, 19601, 23789, 32768, 0 },
    { 8712, 15051, 19503, 32768, 0 },
    { 6170, 11327, 15434, 32768, 0 },
    { 4742, 8926, 12538, 32768, 0 },
    { 3803, 7317, 10546, 32768, 0 },
    { 1696, 3317, 4871, 32768, 0 },
    { 14392, 19951, 22756, 32768, 0 },
    { 15978, 23218, 26818, 32768, 0 },
    { 12187, 19474, 23889, 32768, 0 },
    { 9176, 15640, 20259, 32768, 0 },
    { 7068, 12655, 17028, 32768, 0 },
    { 5656, 10442, 14472, 32768, 0 },
    { 2580, 4992, 7244, 32768, 0 },
    { 12136, 18049, 21426, 32768, 0 },
    { 13784, 20721, 24481, 32768, 0 },
    { 10836, 17621, 21900, 32768, 0 },
    { 8372, 14444, 18847, 32768, 0 },
    { 6523, 11779, 16000, 32768, 0 },
    { 5337, 9898, 13760, 32768, 0 },
    { 3034, 5860, 8462, 32768, 0 }
};

template <typename Source, std::size_t N>
void copy_table(const Source& source, std::array<uint16_t, N>& destination) {
    static_assert(sizeof(source) == sizeof(uint16_t) * N);
    std::memcpy(destination.data(), &source, sizeof(source));
}

template <std::size_t N>
std::span<uint16_t> cdf_row(std::array<uint16_t, N>& table, std::size_t row,
                            std::size_t row_count, std::size_t row_width) {
    if (row_width == 0 || N % row_width != 0 || N / row_width != row_count || row >= row_count) {
        return {};
    }
    return {table.data() + row * row_width, row_width};
}

// --- Palette (spec 10:1755-1920) ---

// Default_Palette_Y_Mode_Cdf[7][3][3]: has_palette_y, bsizeCtx x ctx, 2-ary
// cdf row plus counter.
constexpr uint16_t kDefaultPalYModeCdf[7][3][3] = {
    {{31676, 32768, 0}, {3419, 32768, 0}, {1261, 32768, 0}},
    {{31912, 32768, 0}, {2859, 32768, 0}, {980, 32768, 0}},
    {{31823, 32768, 0}, {3400, 32768, 0}, {781, 32768, 0}},
    {{32030, 32768, 0}, {3561, 32768, 0}, {904, 32768, 0}},
    {{32309, 32768, 0}, {7337, 32768, 0}, {1462, 32768, 0}},
    {{32265, 32768, 0}, {4015, 32768, 0}, {1521, 32768, 0}},
    {{32450, 32768, 0}, {7946, 32768, 0}, {129, 32768, 0}},
};

// Default_Palette_Uv_Mode_Cdf[2][3]: has_palette_uv, ctx = (PaletteSizeY > 0).
constexpr uint16_t kDefaultPalUvModeCdf[2][3] = {
    {32461, 32768, 0},
    {21488, 32768, 0},
};

// Default_Palette_Y_Size_Cdf[7][8]: palette size minus 2 (alphabet 2..8).
constexpr uint16_t kDefaultPalYSizeCdf[7][8] = {
    {7952, 13000, 18149, 21478, 25527, 29241, 32768, 0},
    {7139, 11421, 16195, 19544, 23666, 28073, 32768, 0},
    {7788, 12741, 17325, 20500, 24315, 28530, 32768, 0},
    {8271, 14064, 18246, 21564, 25071, 28533, 32768, 0},
    {12725, 19180, 21863, 24839, 27535, 30120, 32768, 0},
    {9711, 14888, 16923, 21052, 25661, 27875, 32768, 0},
    {14940, 20797, 21678, 24186, 27033, 28999, 32768, 0},
};

// Default_Palette_Uv_Size_Cdf[7][8].
constexpr uint16_t kDefaultPalUvSizeCdf[7][8] = {
    {8713, 19979, 27128, 29609, 31331, 32272, 32768, 0},
    {5839, 15573, 23581, 26947, 29848, 31700, 32768, 0},
    {4426, 11260, 17999, 21483, 25863, 29430, 32768, 0},
    {3228, 9464, 14993, 18089, 22523, 27420, 32768, 0},
    {3768, 8886, 13091, 17852, 22495, 27207, 32768, 0},
    {2464, 8451, 12861, 21632, 25525, 28555, 32768, 0},
    {1269, 5435, 10433, 18963, 21700, 25865, 32768, 0},
};

// Default_Palette_Y_Color_Cdf[7][5]: color-index map symbol, ragged rows of
// (palette size + 1) entries including the trailing adaptation counter.
// Row offset table: kPalColorRowOffset[sizeMinus2 * 5 + colorCtx].
constexpr uint32_t kPalColorRowOffset[36] = {
    0, 3, 6, 9, 12, 15, 19, 23,
    27, 31, 35, 40, 45, 50, 55, 60,
    66, 72, 78, 84, 90, 97, 104, 111,
    118, 125, 133, 141, 149, 157, 165, 174,
    183, 192, 201,
    201,
};
constexpr uint16_t kDefaultPalYColorCdf[210] = {
    28710, 32768, 0, 16384, 32768, 0, 10553, 32768,
    0, 27036, 32768, 0, 31603, 32768, 0, 27877,
    30490, 32768, 0, 11532, 25697, 32768, 0, 6544,
    30234, 32768, 0, 23018, 28072, 32768, 0, 31915,
    32385, 32768, 0, 25572, 28046, 30045, 32768, 0,
    9478, 21590, 27256, 32768, 0, 7248, 26837, 29824,
    32768, 0, 19167, 24486, 28349, 32768, 0, 31400,
    31825, 32250, 32768, 0, 24779, 26955, 28576, 30282,
    32768, 0, 8669, 20364, 24073, 28093, 32768, 0,
    4255, 27565, 29377, 31067, 32768, 0, 19864, 23674,
    26716, 29530, 32768, 0, 31646, 31893, 32147, 32426,
    32768, 0, 23132, 25407, 26970, 28435, 30073, 32768,
    0, 7443, 17242, 20717, 24762, 27982, 32768, 0,
    6300, 24862, 26944, 28784, 30671, 32768, 0, 18916,
    22895, 25267, 27435, 29652, 32768, 0, 31270, 31550,
    31808, 32059, 32353, 32768, 0, 23105, 25199, 26464,
    27684, 28931, 30318, 32768, 0, 6950, 15447, 18952,
    22681, 25567, 28563, 32768, 0, 7560, 23474, 25490,
    27203, 28921, 30708, 32768, 0, 18544, 22373, 24457,
    26195, 28119, 30045, 32768, 0, 31198, 31451, 31670,
    31882, 32123, 32391, 32768, 0, 21689, 23883, 25163,
    26352, 27506, 28827, 30195, 32768, 0, 6892, 15385,
    17840, 21606, 24287, 26753, 29204, 32768, 0, 5651,
    23182, 25042, 26518, 27982, 29392, 30900, 32768, 0,
    19349, 22578, 24418, 25994, 27524, 29031, 30448, 32768,
    0, 31028, 31270, 31504, 31705, 31927, 32153, 32392,
    32768, 0,
};

// Default_Palette_Uv_Color_Cdf[7][5], same ragged layout.
constexpr uint16_t kDefaultPalUvColorCdf[210] = {
    29089, 32768, 0, 16384, 32768, 0, 8713, 32768,
    0, 29257, 32768, 0, 31610, 32768, 0, 25257,
    29145, 32768, 0, 12287, 27293, 32768, 0, 7033,
    27960, 32768, 0, 20145, 25405, 32768, 0, 30608,
    31639, 32768, 0, 24210, 27175, 29903, 32768, 0,
    9888, 22386, 27214, 32768, 0, 5901, 26053, 29293,
    32768, 0, 18318, 22152, 28333, 32768, 0, 30459,
    31136, 31926, 32768, 0, 22980, 25479, 27781, 29986,
    32768, 0, 8413, 21408, 24859, 28874, 32768, 0,
    2257, 29449, 30594, 31598, 32768, 0, 19189, 21202,
    25915, 28620, 32768, 0, 31844, 32044, 32281, 32518,
    32768, 0, 22217, 24567, 26637, 28683, 30548, 32768,
    0, 7307, 16406, 19636, 24632, 28424, 32768, 0,
    4441, 25064, 26879, 28942, 30919, 32768, 0, 17210,
    20528, 23319, 26750, 29582, 32768, 0, 30674, 30953,
    31396, 31735, 32207, 32768, 0, 21239, 23168, 25044,
    26962, 28705, 30506, 32768, 0, 6545, 15012, 18004,
    21817, 25503, 28701, 32768, 0, 3448, 26295, 27437,
    28704, 30126, 31442, 32768, 0, 15889, 18323, 21704,
    24698, 26976, 29690, 32768, 0, 30988, 31204, 31479,
    31734, 31983, 32325, 32768, 0, 21442, 23288, 24758,
    26246, 27649, 28980, 30563, 32768, 0, 5863, 14933,
    17552, 20668, 23683, 26411, 29273, 32768, 0, 3415,
    25810, 26877, 27990, 29223, 30394, 31618, 32768, 0,
    17965, 20084, 22232, 23974, 26274, 28402, 30390, 32768,
    0, 31190, 31329, 31516, 31679, 31825, 32026, 32322,
    32768, 0,
};

} // namespace

bool Av1CdfContext::intra_mode_context(unsigned mode, unsigned& context) {
    if (mode >= kIntraModeContext.size()) return false;
    context = kIntraModeContext[mode];
    return true;
}

bool Av1CdfContext::block_size_group(unsigned block_size, unsigned& group) {
    if (block_size >= kSizeGroup.size()) return false;
    group = kSizeGroup[block_size];
    return true;
}

bool Av1CdfContext::uv_cfl_allowed(bool lossless, bool plane_residual_is_4x4,
                                  unsigned max_luma_block_dimension) {
    if (max_luma_block_dimension == 0) return false;
    if (lossless) return plane_residual_is_4x4;
    return max_luma_block_dimension <= 32;
}

bool Av1CdfContext::partition_context(unsigned block_width,
                                     bool above_available, unsigned above_width_log2,
                                     bool left_available, unsigned left_height_log2,
                                     unsigned& context) {
    unsigned block_width_log2 = 0;
    switch (block_width) {
        case 8: block_width_log2 = 1; break;
        case 16: block_width_log2 = 2; break;
        case 32: block_width_log2 = 3; break;
        case 64: block_width_log2 = 4; break;
        case 128: block_width_log2 = 5; break;
        default: return false;
    }
    if ((above_available && above_width_log2 > 5) ||
        (left_available && left_height_log2 > 5)) return false;

    const unsigned above = above_available && above_width_log2 < block_width_log2;
    const unsigned left = left_available && left_height_log2 < block_width_log2;
    context = left * 2u + above;
    return true;
}

unsigned Av1CdfContext::skip_context(bool above_available, bool above_skip,
                                    bool left_available, bool left_skip) {
    return static_cast<unsigned>(above_available && above_skip) +
           static_cast<unsigned>(left_available && left_skip);
}

Av1CdfContext Av1CdfContext::from_defaults() {
    Av1CdfContext out;

    copy_table(kDefaultIntraFrameYModeCdf, out.intra_frame_y_mode_);

    copy_table(kDefaultYModeCdf, out.y_mode_);

    copy_table(kDefaultUvModeCflNotAllowedCdf, out.uv_mode_cfl_not_allowed_);

    copy_table(kDefaultUvModeCflAllowedCdf, out.uv_mode_cfl_allowed_);

    copy_table(kDefaultAngleDeltaCdf, out.angle_delta_);

    copy_table(kDefaultIntrabcCdf, out.intrabc_);

    copy_table(kDefaultPartitionW8Cdf, out.partition_w8_);

    copy_table(kDefaultPartitionW16Cdf, out.partition_w16_);

    copy_table(kDefaultPartitionW32Cdf, out.partition_w32_);

    copy_table(kDefaultPartitionW64Cdf, out.partition_w64_);

    copy_table(kDefaultPartitionW128Cdf, out.partition_w128_);

    copy_table(kDefaultSkipCdf, out.skip_);

    copy_table(kDefaultTx8x8Cdf, out.tx_8x8_);

    copy_table(kDefaultTx16x16Cdf, out.tx_16x16_);

    copy_table(kDefaultTx32x32Cdf, out.tx_32x32_);

    copy_table(kDefaultTx64x64Cdf, out.tx_64x64_);

    copy_table(kDefaultFilterIntraModeCdf, out.filter_intra_mode_);

    copy_table(kDefaultFilterIntraCdf, out.filter_intra_);

    copy_table(kDefaultTxbSkipCdf, out.txb_skip_);
    copy_table(kDefaultEobPt16Luma2d, out.eob_pt_16_luma_2d_);
    copy_table(kDefaultEobExtra4x4Luma, out.eob_extra_4x4_luma_);
    copy_table(kDefaultCoeffBaseEob4x4Luma, out.coeff_base_eob_4x4_luma_);
    copy_table(kDefaultCoeffBase4x4Luma, out.coeff_base_4x4_luma_);
    copy_table(kDefaultCoeffBr4x4Luma, out.coeff_br_4x4_luma_);
    copy_table(kDefaultDcSignLuma, out.dc_sign_luma_);

    copy_table(kDefaultPalYModeCdf, out.pal_y_mode_);
    copy_table(kDefaultPalUvModeCdf, out.pal_uv_mode_);
    copy_table(kDefaultPalYSizeCdf, out.pal_y_size_);
    copy_table(kDefaultPalUvSizeCdf, out.pal_uv_size_);
    copy_table(kDefaultPalYColorCdf, out.pal_y_color_);
    copy_table(kDefaultPalUvColorCdf, out.pal_uv_color_);

    return out;
}

std::span<uint16_t> Av1CdfContext::partition(unsigned block_width, unsigned context) {
    switch (block_width) {
        case 8: return cdf_row(partition_w8_, context, 4, 5);
        case 16: return cdf_row(partition_w16_, context, 4, 11);
        case 32: return cdf_row(partition_w32_, context, 4, 11);
        case 64: return cdf_row(partition_w64_, context, 4, 11);
        case 128: return cdf_row(partition_w128_, context, 4, 9);
        default: return {};
    }
}

std::span<uint16_t> Av1CdfContext::partition_for_block(unsigned block_width,
                                                       bool above_available,
                                                       unsigned above_width_log2,
                                                       bool left_available,
                                                       unsigned left_height_log2) {
    unsigned context = 0;
    if (!partition_context(block_width, above_available, above_width_log2,
                           left_available, left_height_log2, context)) return {};
    return partition(block_width, context);
}

std::span<uint16_t> Av1CdfContext::skip(unsigned context) {
    return cdf_row(skip_, context, 3, 3);
}

std::span<uint16_t> Av1CdfContext::skip_for_neighbors(bool above_available,
                                                      bool above_skip,
                                                      bool left_available,
                                                      bool left_skip) {
    return skip(skip_context(above_available, above_skip, left_available, left_skip));
}

std::span<uint16_t> Av1CdfContext::intra_frame_y_mode(unsigned above_context,
                                                       unsigned left_context) {
    if (above_context >= 5 || left_context >= 5) return {};
    return cdf_row(intra_frame_y_mode_, above_context * 5 + left_context, 25, 14);
}

std::span<uint16_t> Av1CdfContext::intra_frame_y_mode_for_neighbors(
    bool above_available, unsigned above_mode,
    bool left_available, unsigned left_mode) {
    unsigned above_context = 0;
    unsigned left_context = 0;
    if (above_available && !intra_mode_context(above_mode, above_context)) return {};
    if (left_available && !intra_mode_context(left_mode, left_context)) return {};
    return intra_frame_y_mode(above_context, left_context);
}

std::span<uint16_t> Av1CdfContext::y_mode(unsigned block_size_group) {
    return cdf_row(y_mode_, block_size_group, 4, 14);
}

std::span<uint16_t> Av1CdfContext::y_mode_for_block_size(unsigned block_size) {
    unsigned group = 0;
    if (!block_size_group(block_size, group)) return {};
    return y_mode(group);
}

std::span<uint16_t> Av1CdfContext::uv_mode(bool cfl_allowed, unsigned luma_mode) {
    if (cfl_allowed) return cdf_row(uv_mode_cfl_allowed_, luma_mode, 13, 15);
    return cdf_row(uv_mode_cfl_not_allowed_, luma_mode, 13, 14);
}

std::span<uint16_t> Av1CdfContext::uv_mode_for_block(
    bool lossless, bool plane_residual_is_4x4,
    unsigned max_luma_block_dimension, unsigned luma_mode) {
    if (max_luma_block_dimension == 0) return {};
    const bool cfl_allowed = uv_cfl_allowed(lossless, plane_residual_is_4x4,
                                            max_luma_block_dimension);
    return uv_mode(cfl_allowed, luma_mode);
}

std::span<uint16_t> Av1CdfContext::angle_delta(unsigned directional_mode) {
    return cdf_row(angle_delta_, directional_mode, 8, 8);
}

std::span<uint16_t> Av1CdfContext::angle_delta_for_mode(unsigned intra_mode) {
    constexpr unsigned kVPred = 1;
    constexpr unsigned kD67Pred = 8;
    if (intra_mode < kVPred || intra_mode > kD67Pred) return {};
    return angle_delta(intra_mode - kVPred);
}

std::span<uint16_t> Av1CdfContext::intrabc() {
    return {intrabc_.data(), intrabc_.size()};
}

std::span<uint16_t> Av1CdfContext::tx_size(unsigned max_transform_size, unsigned context) {
    switch (max_transform_size) {
        case 8: return cdf_row(tx_8x8_, context, 3, 3);
        case 16: return cdf_row(tx_16x16_, context, 3, 4);
        case 32: return cdf_row(tx_32x32_, context, 3, 4);
        case 64: return cdf_row(tx_64x64_, context, 3, 4);
        default: return {};
    }
}

std::span<uint16_t> Av1CdfContext::filter_intra_mode() {
    return {filter_intra_mode_.data(), filter_intra_mode_.size()};
}

std::span<uint16_t> Av1CdfContext::filter_intra(unsigned block_size) {
    return cdf_row(filter_intra_, block_size, 22, 3);
}

std::span<uint16_t> Av1CdfContext::txb_skip(unsigned q_context, unsigned tx_size,
                                            unsigned context) {
    if (q_context >= 4 || tx_size >= 5 || context >= 13) return {};
    const std::size_t row = (q_context * 5u + tx_size) * 13u + context;
    return cdf_row(txb_skip_, row, 4u * 5u * 13u, 3);
}

std::span<uint16_t> Av1CdfContext::eob_pt_16_luma_2d() {
    return {eob_pt_16_luma_2d_.data(), eob_pt_16_luma_2d_.size()};
}

std::span<uint16_t> Av1CdfContext::eob_extra_4x4_luma(unsigned context) {
    return cdf_row(eob_extra_4x4_luma_, context, 3, 3);
}

std::span<uint16_t> Av1CdfContext::coeff_base_eob_4x4_luma(unsigned context) {
    return cdf_row(coeff_base_eob_4x4_luma_, context, 4, 4);
}

std::span<uint16_t> Av1CdfContext::coeff_base_4x4_luma(unsigned context) {
    return cdf_row(coeff_base_4x4_luma_, context, 26, 5);
}

std::span<uint16_t> Av1CdfContext::coeff_br_4x4_luma(unsigned context) {
    return cdf_row(coeff_br_4x4_luma_, context, 21, 5);
}

std::span<uint16_t> Av1CdfContext::dc_sign_luma(unsigned context) {
    return cdf_row(dc_sign_luma_, context, 3, 3);
}


std::span<uint16_t> Av1CdfContext::pal_y_mode(unsigned bsize_ctx, unsigned context) {
    if (bsize_ctx >= 7 || context >= 3) return {};
    return cdf_row(pal_y_mode_, bsize_ctx * 3 + context, 21, 3);
}

std::span<uint16_t> Av1CdfContext::pal_uv_mode(unsigned context) {
    if (context >= 2) return {};
    return cdf_row(pal_uv_mode_, context, 2, 3);
}

std::span<uint16_t> Av1CdfContext::pal_y_size(unsigned bsize_ctx) {
    if (bsize_ctx >= 7) return {};
    return cdf_row(pal_y_size_, bsize_ctx, 7, 8);
}

std::span<uint16_t> Av1CdfContext::pal_uv_size(unsigned bsize_ctx) {
    if (bsize_ctx >= 7) return {};
    return cdf_row(pal_uv_size_, bsize_ctx, 7, 8);
}

std::span<uint16_t> Av1CdfContext::pal_y_color(unsigned size_minus_2, unsigned color_context) {
    if (size_minus_2 >= 7 || color_context >= 5) return {};
    const std::size_t row = size_minus_2 * 5 + color_context;
    const std::size_t offset = kPalColorRowOffset[row];
    const std::size_t width = size_minus_2 + 3;  // palette size + counter
    return {pal_y_color_.data() + offset, width};
}

std::span<uint16_t> Av1CdfContext::pal_uv_color(unsigned size_minus_2, unsigned color_context) {
    if (size_minus_2 >= 7 || color_context >= 5) return {};
    const std::size_t row = size_minus_2 * 5 + color_context;
    const std::size_t offset = kPalColorRowOffset[row];
    const std::size_t width = size_minus_2 + 3;
    return {pal_uv_color_.data() + offset, width};
}

bool Av1CdfContext::palette_color_context(unsigned score, unsigned& context) {
    // 10 Palette_Color_Context: map a neighbor-match score to the symbol
    // context, or report that no context exists (score 0/1/3/4).
    constexpr int kMap[9] = {-1, -1, 0, -1, -1, 4, 3, 2, 1};
    if (score >= 9) return false;
    const int mapped = kMap[score];
    if (mapped < 0) return false;
    context = static_cast<unsigned>(mapped);
    return true;
}

unsigned Av1CdfContext::palette_color_multiplier(unsigned plane) {
    // 10: Color_Weight = { 1, 2, 2 } for Y, U, V.
    return plane == 0 ? 1u : 2u;
}

} // namespace litebird
