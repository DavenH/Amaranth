#pragma once

// Coalesced original detail and refresh requests. Callers own dispatch and may
// retain the legacy sticky-refresh policy while native consumers drain requests.
class AsyncUIUpdateIntent final {
public:
    struct Pending {
        int detail {};
        bool refresh {};
    };

    void reduce() { --reductionLevel; }
    void restore();
    void refresh() { refreshRequested = true; }
    Pending take(bool retainRefresh = false);
    void clear();
    bool pending() const { return reductionLevel != 0 || refreshRequested; }
    bool refreshPending() const { return refreshRequested; }
    bool restorationPending() const { return reductionLevel > 0; }
    void clearDetail() { reductionLevel = 0; }
    int level() const { return reductionLevel; }

private:
    int reductionLevel {};
    bool refreshRequested {};
};
