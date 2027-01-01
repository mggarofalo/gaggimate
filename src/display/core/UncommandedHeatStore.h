#ifndef UNCOMMANDEDHEATSTORE_H
#define UNCOMMANDEDHEATSTORE_H

// Keeps the uncommanded-heat alarm (UncommandedHeat.h) across a restart, in an NVS namespace of its own so that
// neither the settings API nor a settings import can clear it. Written only when the alarm is raised or acknowledged.
class UncommandedHeatStore {
  public:
    // Whether the alarm was latched when the display last wrote it. False when nothing is stored, and (with a log
    // line) when storage cannot be read: a display that cannot read its storage must still start.
    bool load();
    // False when the state could not be written; what was stored before is then still there.
    bool save(bool latched);
};

#endif // UNCOMMANDEDHEATSTORE_H
