#include "Balance/BalanceEngine.h"
#include "Balance/ProfileManager.h"
#include <cmath>
#include <iostream>

using namespace cray::blueprint;
using namespace cray::blueprint::balance;

namespace
{
bool expect(bool condition, const char* message)
{
    if (!condition)
    {
        std::cerr << "[FAIL] " << message << "\n";
        return false;
    }
    return true;
}

engine::EngineAnalysisSnapshot makeTestSnapshot(float beatLufs, float vocalLufs, float adlibLufs)
{
    engine::EngineAnalysisSnapshot snap;
    snap.elapsedAnalysisSec = 14.0;
    snap.analysisProgress = 1.0f;
    snap.connectedFeedCount = 3;
    snap.activeFeedCount = 3;

    auto fillFeed = [&](int idx, MusicalRole role, const char* name, float lufs)
    {
        auto& f = snap.feeds[static_cast<size_t>(idx)];
        f.feedIndex = idx;
        f.connected = true;
        f.channelCount = 2;
        f.role = role;
        f.customLabel = name;
        f.metrics.isActive = true;
        f.metrics.shortTermValid = true;
        f.metrics.integratedValid = true;
        f.metrics.activeDurationSec = 10.0;
        f.metrics.integratedLufs = lufs;
        f.metrics.shortTermLufs = lufs;
        f.metrics.crestFactorDb = 8.5f;
        f.metrics.signalStability = 0.9f;
    };

    fillFeed(0, MusicalRole::Beat, "Beat", beatLufs);
    fillFeed(1, MusicalRole::LeadVocal, "Voz principal", vocalLufs);
    fillFeed(2, MusicalRole::Adlibs, "Adlibs", adlibLufs);
    return snap;
}

bool testGenreDifferentiationAndRelativeInvariance()
{
    bool ok = true;

    // Input: Beat at -10 LUFS, Lead Vocal at -12 LUFS (vocal is 2 LU quieter than beat)
    const auto snapA = makeTestSnapshot(-10.0f, -12.0f, -17.0f);
    const auto reggaetonReport = BalanceEngine::computeBalance(snapA, MusicGenre::ReggaetonComercial, BalanceFocus::Balanced);
    const auto bluesReport = BalanceEngine::computeBalance(snapA, MusicGenre::Blues, BalanceFocus::Balanced);

    // In Reggaeton Comercial, Beat target is -3.0 LU below LeadVocal (-15.0 LUFS), so Beat needs -5.0 dB
    // In Blues, Beat target is -1.2 LU below LeadVocal (-13.2 LUFS), so Beat needs -3.2 dB
    const float regAdj = reggaetonReport.recommendations[0].adjustmentDb;
    const float bluesAdj = bluesReport.recommendations[0].adjustmentDb;

    ok &= expect(std::abs(regAdj - (-5.0f)) < 0.1f, "Reggaeton Beat adjustment should be -5.0 dB");
    ok &= expect(std::abs(bluesAdj - (-3.2f)) < 0.1f, "Blues Beat adjustment should be -3.2 dB");
    ok &= expect(std::abs(regAdj - bluesAdj) > 1.0f, "Different genres must produce differentiated recommendations");

    // Relative invariance: shift ALL inputs down by -6 dB -> relative adjustments must stay identical!
    const auto snapShifted = makeTestSnapshot(-16.0f, -18.0f, -23.0f);
    const auto shiftedReport = BalanceEngine::computeBalance(snapShifted, MusicGenre::ReggaetonComercial, BalanceFocus::Balanced);

    ok &= expect(std::abs(shiftedReport.recommendations[0].adjustmentDb - regAdj) < 0.05f,
                 "Balance engine must be invariant to absolute level shifts");
    ok &= expect(reggaetonReport.confidencePercent > 80.0f, "Confidence should be high for stable 10s feeds");

    return ok;
}

bool testCustomProfileJsonRoundTrip()
{
    bool ok = true;
    auto prof = ProfileManager::createFromGenre("Mi Trap Oscuro", MusicGenre::Trap);
    prof.roleOffsetsLu[static_cast<size_t>(MusicalRole::Beat)] = -1.0f;

    const auto json = ProfileManager::exportProfileToJson(prof);
    CustomBalanceProfile imported;
    ok &= expect(ProfileManager::importProfileFromJson(json, imported), "JSON import should succeed");
    ok &= expect(imported.name == "Mi Trap Oscuro", "Imported profile name should match");
    ok &= expect(imported.baseGenre == MusicGenre::Trap, "Imported base genre should match");
    ok &= expect(std::abs(imported.roleOffsetsLu[static_cast<size_t>(MusicalRole::Beat)] - (-1.0f)) < 0.01f,
                 "Imported custom offset should match");
    return ok;
}

bool testConfidenceUsesShortestFeedDuration()
{
    bool ok = true;
    auto allLong = makeTestSnapshot(-10.0f, -12.0f, -17.0f);
    const auto longReport = BalanceEngine::computeBalance(allLong, MusicGenre::ReggaetonComercial, BalanceFocus::Balanced);

    auto oneShort = allLong;
    oneShort.feeds[2].metrics.activeDurationSec = 1.0;
    const auto shortReport = BalanceEngine::computeBalance(oneShort, MusicGenre::ReggaetonComercial, BalanceFocus::Balanced);

    ok &= expect(longReport.confidencePercent > shortReport.confidencePercent,
                 "Confidence must decrease when the shortest evaluated feed has less active analysis time");
    ok &= expect(shortReport.confidencePercent < 90.0f,
                 "A feed with only one second of active analysis must not produce near-maximum confidence");
    return ok;
}

bool testShortTermLufsTakesPriorityForLiveBalance()
{
    bool ok = true;
    auto snapshot = makeTestSnapshot(-10.0f, -12.0f, -17.0f);

    // Simulate a section change: the current short-term level differs from the
    // longer integrated measurement accumulated earlier in the song.
    snapshot.feeds[0].metrics.shortTermLufs = -6.0f;
    snapshot.feeds[1].metrics.shortTermLufs = -9.0f;
    snapshot.feeds[2].metrics.shortTermLufs = -14.0f;

    const auto report = BalanceEngine::computeBalance(
        snapshot, MusicGenre::ReggaetonComercial, BalanceFocus::Balanced);

    ok &= expect(std::abs(report.recommendations[0].measuredLufs - (-6.0f)) < 0.01f,
                 "Live balance must use valid Short-Term LUFS instead of stale Integrated LUFS");
    ok &= expect(std::abs(report.recommendations[1].measuredLufs - (-9.0f)) < 0.01f,
                 "Lead vocal measurement must follow the current Short-Term window");

    // Before the 3-second Short-Term window is complete, Integrated remains a valid fallback.
    snapshot.feeds[2].metrics.shortTermValid = false;
    const auto fallbackReport = BalanceEngine::computeBalance(
        snapshot, MusicGenre::ReggaetonComercial, BalanceFocus::Balanced);
    ok &= expect(std::abs(fallbackReport.recommendations[2].measuredLufs - (-17.0f)) < 0.01f,
                 "Integrated LUFS must remain the fallback while Short-Term LUFS is invalid");
    return ok;
}

bool testInvalidLufsCannotProduceRecommendations()
{
    bool ok = true;
    auto snapshot = makeTestSnapshot(-10.0f, -12.0f, -17.0f);
    for (auto& feed : snapshot.feeds)
    {
        feed.metrics.integratedValid = false;
        feed.metrics.shortTermValid = false;
    }

    const auto report = BalanceEngine::computeBalance(snapshot, MusicGenre::ReggaetonComercial, BalanceFocus::Balanced);
    ok &= expect(report.anchorFeedIndex == -1, "No feed with invalid LUFS may be selected as the balance anchor");
    ok &= expect(report.confidencePercent == 0.0f, "Invalid loudness data must produce zero confidence");
    for (const auto& recommendation : report.recommendations)
        ok &= expect(recommendation.status == BalanceStatus::Inactive,
                     "Invalid LUFS must not produce an actionable balance recommendation");
    return ok;
}

} // namespace

int main()
{
    bool ok = true;
    ok &= testGenreDifferentiationAndRelativeInvariance();
    ok &= testCustomProfileJsonRoundTrip();
    ok &= testConfidenceUsesShortestFeedDuration();
    ok &= testShortTermLufsTakesPriorityForLiveBalance();
    ok &= testInvalidLufsCannotProduceRecommendations();

    if (!ok)
        return 1;

    std::cout << "[PASS] All CRAY LDR MIX BLUEPRINT Phase 4 BalanceEngineTests passed.\n";
    return 0;
}
