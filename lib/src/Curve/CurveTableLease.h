#pragma once

// Participating control-thread owners share the process-global Curve table.
// Keep the lease alive until all of that owner's rasterizers/voices are gone.
class CurveTableLease final {
public:
    CurveTableLease();
    ~CurveTableLease();

    CurveTableLease(const CurveTableLease&) = delete;
    CurveTableLease& operator=(const CurveTableLease&) = delete;
};
