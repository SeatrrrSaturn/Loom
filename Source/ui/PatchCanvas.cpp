#include "PatchCanvas.h"

#include "PluginProcessor.h"

#include <algorithm>
#include <cmath>

namespace loom
{

namespace
{
constexpr float kGrid = 28.0f;

juce::String twoDigit (int v)
{
    return juce::String (v).paddedLeft ('0', 2);
}
}

PatchCanvas::PatchCanvas (LoomAudioProcessor& p)
    : processor (p)
{
    setWantsKeyboardFocus (true);
    setOpaque (true);
    startTimerHz (15);
}

PatchCanvas::~PatchCanvas()
{
    stopTimer();
}

void PatchCanvas::timerCallback()
{
    if (isShowing())
        repaint();
}

// ---------------------------------------------------------------------------
// Model <-> view
// ---------------------------------------------------------------------------
void PatchCanvas::loadPatch (const PatchSpec& spec, bool pushToProcessor)
{
    model = spec;
    rebuildViews();
    repaint();

    if (pushToProcessor)
        processor.commitPatch (model);

    if (onModelChanged)
        onModelChanged();
}

int PatchCanvas::jackCount() const
{
    int n = 0;
    for (auto& m : model.modules)
        if (auto* d = Registry::find (m.type))
            n += (int) (d->ins.size() + d->outs.size());
    return n;
}

void PatchCanvas::rebuildViews()
{
    nodes.clear();
    nodes.reserve (model.modules.size());

    for (auto& m : model.modules)
    {
        NodeView v;
        v.id = m.id;
        v.desc = Registry::find (m.type);
        if (v.desc == nullptr)
            continue;
        v.x = m.x;
        v.y = m.y;
        v.values = m.params;
        rebuildView (v);
        nodes.push_back (v);
    }

    refreshConnections();
}

void PatchCanvas::rebuildView (NodeView& v)
{
    const auto* d = v.desc;
    const int params = (int) d->params.size();
    const int cols = params > 6 ? 4 : 3;
    const int rows = params == 0 ? 0 : (params + cols - 1) / cols;
    const int maxJacks = juce::jmax ((int) d->ins.size(), (int) d->outs.size());

    float w = juce::jmax (148.0f, 24.0f + (float) maxJacks * 26.0f);
    w = juce::jmax (w, 20.0f + (float) cols * 46.0f);

    const float titleH = 26.0f;
    const float jackH  = maxJacks > 0 ? 40.0f : 6.0f;
    const float paramH = rows == 0 ? 8.0f : (float) rows * 50.0f + 6.0f;

    v.w = w;
    v.h = titleH + jackH + paramH + jackH;
    v.bounds = { v.x, v.y, v.w, v.h };
    v.title = { v.x, v.y, v.w, titleH };

    const float y = v.y;

    for (int i = 0; i < (int) d->ins.size() && i < kMaxPorts; ++i)
    {
        const float slot = (v.w - 16.0f) / (float) d->ins.size();
        v.ins[i] = { v.x + 8.0f + slot * ((float) i + 0.5f), y + titleH + 16.0f };
    }

    for (int i = 0; i < (int) d->outs.size() && i < kMaxPorts; ++i)
    {
        const float slot = (v.w - 16.0f) / (float) d->outs.size();
        v.outs[i] = { v.x + 8.0f + slot * ((float) i + 0.5f), y + titleH + jackH + paramH + 16.0f };
    }

    const float cellW = (v.w - 20.0f) / (float) cols;
    const float top = y + titleH + jackH + 8.0f;

    for (int i = 0; i < params; ++i)
    {
        const int cx = i % cols, cy = i / cols;
        const juce::Point<float> centre { v.x + 10.0f + cellW * ((float) cx + 0.5f),
                                          top + (float) cy * 50.0f + 18.0f };
        v.knobs[i] = centre;
    }

    for (int i = 0; i < kMaxPorts; ++i)
        v.insOn[i] = v.outsOn[i] = false;
}

void PatchCanvas::refreshConnections()
{
    for (auto& v : nodes)
        for (int i = 0; i < kMaxPorts; ++i)
            v.insOn[i] = v.outsOn[i] = false;

    for (auto& c : model.cables)
    {
        auto* a = findNode (c.srcId);
        auto* b = findNode (c.dstId);
        if (a != nullptr && c.srcPort >= 0 && c.srcPort < kMaxPorts) a->outsOn[c.srcPort] = true;
        if (b != nullptr && c.dstPort >= 0 && c.dstPort < kMaxPorts) b->insOn[c.dstPort] = true;
    }
}

PatchCanvas::NodeView* PatchCanvas::findNode (int id)
{
    for (auto& v : nodes)
        if (v.id == id)
            return &v;
    return nullptr;
}

const PatchCanvas::NodeView* PatchCanvas::findNode (int id) const
{
    for (auto& v : nodes)
        if (v.id == id)
            return &v;
    return nullptr;
}

juce::Point<float> PatchCanvas::toWorld (juce::Point<float> s) const
{
    return { (s.x - pan.x) / zoom, (s.y - pan.y) / zoom };
}

juce::Point<float> PatchCanvas::toScreen (juce::Point<float> w) const
{
    return { w.x * zoom + pan.x, w.y * zoom + pan.y };
}

// ---------------------------------------------------------------------------
// Painting
// ---------------------------------------------------------------------------
juce::Path PatchCanvas::cablePath (const PatchCable& c) const
{
    juce::Path p;
    const auto* a = findNode (c.srcId);
    const auto* b = findNode (c.dstId);
    if (a == nullptr || b == nullptr)
        return p;
    if (c.srcPort < 0 || c.srcPort >= (int) a->desc->outs.size())
        return p;
    if (c.dstPort < 0 || c.dstPort >= (int) b->desc->ins.size())
        return p;

    const juce::Point<float> p0 = a->outs[c.srcPort];
    const juce::Point<float> p1 = b->ins[c.dstPort];
    const float sag = 26.0f + std::abs (p1.y - p0.y) * 0.22f + std::abs (p1.x - p0.x) * 0.08f;

    p.startNewSubPath (p0);
    p.cubicTo ({ p0.x, p0.y + sag }, { p1.x, p1.y - sag }, p1);
    return p;
}

void PatchCanvas::paint (juce::Graphics& g)
{
    g.fillAll (theme::col::bg);

    // dot grid
    {
        const float spacing = kGrid * zoom;
        if (spacing > 6.0f)
        {
            g.setColour (theme::col::bgGrid);
            float ox = std::fmod (pan.x, spacing);
            if (ox < 0.0f) ox += spacing;
            float oy = std::fmod (pan.y, spacing);
            if (oy < 0.0f) oy += spacing;

            for (float x = ox; x < (float) getWidth(); x += spacing)
                for (float y = oy; y < (float) getHeight(); y += spacing)
                    g.fillRect (x, y, 1.0f, 1.0f);
        }
    }

    g.saveState();
    g.addTransform (juce::AffineTransform::scale (zoom).translated (pan.x, pan.y));

    // cables under the cards' titles but above bodies: draw them after modules,
    // so patches stay readable; we draw modules first, cables last.
    for (auto& v : nodes)
    {
        const auto catColour = theme::forCategory (v.desc->category);
        const auto* d = v.desc;

        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.fillRoundedRectangle (v.bounds.translated (0.0f, 3.0f), 3.0f);

        g.setColour (theme::col::panel);
        g.fillRoundedRectangle (v.bounds, 2.5f);
        g.setColour (theme::col::line);
        g.drawRoundedRectangle (v.bounds, 2.5f, 1.0f);

        g.setColour (theme::col::panelTop);
        g.fillRect (v.title);
        g.setColour (catColour.withAlpha (0.9f));
        g.fillRect (v.title.withWidth (3.0f));
        g.setColour (theme::col::line);
        g.drawLine (v.title.getX(), v.title.getBottom(), v.title.getRight(), v.title.getBottom(), 1.0f);

        g.setColour (theme::col::text);
        g.setFont (theme::sans (11.0f, true).withExtraKerningFactor (0.13f));
        g.drawText (juce::String (d->name).toUpperCase(),
                    v.title.reduced (10.0f, 0.0f).withTrimmedRight (26.0f),
                    juce::Justification::centredLeft, false);

        g.setColour (theme::col::textFaint);
        g.setFont (theme::micro (8.0f));
        g.drawText ("#" + twoDigit (v.id), v.title.reduced (6.0f, 0.0f),
                    juce::Justification::centredRight, false);

        // jacks
        for (int i = 0; i < (int) d->ins.size() && i < kMaxPorts; ++i)
        {
            const auto c = theme::forPort (d->ins[(size_t) i].kind);
            const bool hot = v.insOn[i] || (hoverJackId == v.id && hoverJackPort == i && ! hoverJackIsOutput);
            const juce::Rectangle<float> r (v.ins[i].x - 7.5f, v.ins[i].y - 7.5f, 15.0f, 15.0f);

            g.setColour (theme::col::panelDeep);
            g.fillEllipse (r);
            g.setColour (c.withAlpha (hot ? 1.0f : 0.5f));
            g.drawEllipse (r, 1.4f);

            if (v.insOn[i])
            {
                g.setColour (c.withAlpha (0.35f));
                g.fillEllipse (r.reduced (4.0f));
            }
            else
            {
                g.setColour (c.withAlpha (0.5f));
                g.fillEllipse (r.reduced (5.5f));
            }

            if (hot && hoverJackId == v.id && hoverJackPort == i)
            {
                g.setColour (juce::Colours::white.withAlpha (0.5f));
                g.drawEllipse (r.expanded (2.0f), 1.0f);
            }

            g.setColour (theme::col::textDim);
            g.setFont (theme::micro (7.5f));
            g.drawText (d->ins[(size_t) i].name,
                        juce::Rectangle<float> (v.ins[i].x - 22.0f, v.ins[i].y + 8.0f, 44.0f, 10.0f),
                        juce::Justification::centred, false);
        }

        for (int i = 0; i < (int) d->outs.size() && i < kMaxPorts; ++i)
        {
            const auto c = theme::forPort (d->outs[(size_t) i].kind);
            const bool hot = v.outsOn[i] || (hoverJackId == v.id && hoverJackPort == i && hoverJackIsOutput);
            const juce::Rectangle<float> r (v.outs[i].x - 7.5f, v.outs[i].y - 7.5f, 15.0f, 15.0f);

            g.setColour (theme::col::panelDeep);
            g.fillEllipse (r);
            g.setColour (c.withAlpha (hot ? 1.0f : 0.5f));
            g.drawEllipse (r, 1.4f);

            if (v.outsOn[i])
            {
                g.setColour (c.withAlpha (0.35f));
                g.fillEllipse (r.reduced (4.0f));
            }
            else
            {
                g.setColour (c.withAlpha (0.5f));
                g.fillEllipse (r.reduced (5.5f));
            }

            if (hot && hoverJackId == v.id && hoverJackPort == i)
            {
                g.setColour (juce::Colours::white.withAlpha (0.5f));
                g.drawEllipse (r.expanded (2.0f), 1.0f);
            }

            g.setColour (theme::col::textDim);
            g.setFont (theme::micro (7.5f));
            g.drawText (d->outs[(size_t) i].name,
                        juce::Rectangle<float> (v.outs[i].x - 22.0f, v.outs[i].y + 8.0f, 44.0f, 10.0f),
                        juce::Justification::centred, false);
        }

        // parameters
        for (int i = 0; i < (int) d->params.size() && i < kMaxParams; ++i)
        {
            const ParamSpec& spec = d->params[(size_t) i];
            const float value = v.values[(size_t) i];
            const float norm = theme::valueToNorm (spec, value);
            const bool hovered = (hoverParamId == v.id && hoverParamIndex == i) ||
                                 (dragParamId == v.id && dragParamIndex == i);
            const auto centre = v.knobs[i];

            if (spec.steps == 2)
            {
                const juce::Rectangle<float> r (centre.x - 15.0f, centre.y - 7.0f, 30.0f, 14.0f);
                g.setColour (theme::col::panelDeep);
                g.fillRoundedRectangle (r, 7.0f);
                g.setColour (theme::col::line);
                g.drawRoundedRectangle (r, 7.0f, 1.0f);
                g.setColour (value > 0.5f ? catColour : theme::col::textFaint);
                const juce::Point<float> dot (value > 0.5f ? r.getRight() - 7.0f : r.getX() + 7.0f, r.getCentreY());
                g.fillEllipse (juce::Rectangle<float> (dot.x - 4.5f, dot.y - 4.5f, 9.0f, 9.0f));
            }
            else
            {
                theme::drawKnob (g, centre, 16.0f, norm, 0.5f, catColour,
                                 spec.min < 0.0f, spec.steps);
            }

            g.setFont (theme::micro (7.5f));
            g.setColour (hovered ? catColour : theme::col::textDim);
            const juce::String text = hovered ? theme::formatValue (spec, value)
                                              : juce::String (spec.name);
            g.drawText (text, juce::Rectangle<float> (centre.x - 24.0f, centre.y + 15.0f, 48.0f, 10.0f),
                        juce::Justification::centred, false);
        }

        // meters for scope / output
        if (juce::String (d->id) == "scope" || juce::String (d->id) == "out")
        {
            const float level = juce::jlimit (0.0f, 1.0f, processor.engine().getLevel (v.id));
            const juce::Rectangle<float> area (v.x + 12.0f, v.y + v.h - 12.0f, v.w - 24.0f, 3.0f);
            g.setColour (theme::col::panelDeep);
            g.fillRect (area);
            g.setColour (catColour.withAlpha (0.85f));
            g.fillRect (area.withWidth (area.getWidth() * level));
        }
    }

    // cables
    for (int i = 0; i < (int) model.cables.size(); ++i)
    {
        const auto& c = model.cables[(size_t) i];
        const auto* m = model.findModule (c.srcId);
        if (m == nullptr) continue;
        const auto* d = Registry::find (m->type);
        if (d == nullptr) continue;
        if (c.srcPort < 0 || c.srcPort >= (int) d->outs.size()) continue;

        const auto colour = theme::forPort (d->outs[(size_t) c.srcPort].kind);
        const auto path = cablePath (c);
        if (path.isEmpty()) continue;

        const bool hot = hoverCable == i;

        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.strokePath (path, juce::PathStrokeType (hot ? 5.5f : 4.5f),
                      juce::AffineTransform::translation (0.0f, 2.0f));
        g.setColour (colour.withAlpha (hot ? 1.0f : 0.82f));
        g.strokePath (path, juce::PathStrokeType (hot ? 3.4f : 2.6f));
        g.setColour (juce::Colours::white.withAlpha (hot ? 0.45f : 0.18f));
        g.strokePath (path, juce::PathStrokeType (1.0f));
    }

    // cable being dragged
    if (cableDrag)
    {
        auto* src = findNode (cableSrcId);
        if (src != nullptr)
        {
            const juce::Point<float> from = cableFromOutput ? src->outs[cableSrcPort] : src->ins[cableSrcPort];
            juce::Path p;
            const float sag = 26.0f + std::abs (cableCursor.y - from.y) * 0.22f;
            p.startNewSubPath (from);
            if (cableFromOutput)
                p.cubicTo ({ from.x, from.y + sag }, { cableCursor.x, cableCursor.y - sag }, cableCursor);
            else
                p.cubicTo ({ cableCursor.x, cableCursor.y + sag }, { from.x, from.y - sag }, from);

            const auto colour = cableFromOutput
                                  ? theme::forPort (src->desc->outs[(size_t) cableSrcPort].kind)
                                  : theme::forPort (src->desc->ins[(size_t) cableSrcPort].kind);
            g.setColour (colour.withAlpha (0.95f));
            g.strokePath (p, juce::PathStrokeType (2.6f));
        }
    }

    if (nodes.empty())
    {
        g.setColour (theme::col::textDim);
        g.setFont (theme::sans (13.0f));
        g.drawText ("Right-click anywhere to add a module",
                    getLocalBounds(), juce::Justification::centred, false);
    }

    g.restoreState();

    // zoom readout
    g.setColour (theme::col::textFaint);
    g.setFont (theme::micro (10.0f));
    g.drawText (juce::String (juce::roundToInt (zoom * 100.0f)) + "%  ·  "
                    + juce::String (moduleCount()) + " modules  ·  " + juce::String (cableCount()) + " cables",
                getLocalBounds().reduced (12).removeFromBottom (18),
                juce::Justification::bottomRight, false);
}

void PatchCanvas::resized() {}

// ---------------------------------------------------------------------------
// Hit testing
// ---------------------------------------------------------------------------
bool PatchCanvas::hitJack (juce::Point<float> world, int& idOut, int& portOut, bool& isOutput) const
{
    for (auto it = nodes.rbegin(); it != nodes.rend(); ++it)
    {
        const auto& v = *it;
        for (int i = 0; i < (int) v.desc->outs.size() && i < kMaxPorts; ++i)
            if (v.outs[i].getDistanceFrom (world) < 10.0f)
            {
                idOut = v.id; portOut = i; isOutput = true; return true;
            }
        for (int i = 0; i < (int) v.desc->ins.size() && i < kMaxPorts; ++i)
            if (v.ins[i].getDistanceFrom (world) < 10.0f)
            {
                idOut = v.id; portOut = i; isOutput = false; return true;
            }
    }
    return false;
}

bool PatchCanvas::hitCable (juce::Point<float> world, int& cableIndex) const
{
    for (int i = 0; i < (int) model.cables.size(); ++i)
    {
        const auto path = cablePath (model.cables[(size_t) i]);
        if (path.isEmpty()) continue;

        for (int s = 0; s <= 24; ++s)
        {
            const auto pt = path.getPointAlongPath (path.getLength() * (float) s / 24.0f);
            if (pt.getDistanceFrom (world) < 6.0f / zoom)
            {
                cableIndex = i;
                return true;
            }
        }
    }
    return false;
}

// ---------------------------------------------------------------------------
// Mouse
// ---------------------------------------------------------------------------
void PatchCanvas::mouseDown (const juce::MouseEvent& e)
{
    grabKeyboardFocus();
    const auto world = toWorld (e.position);

    int id = 0, port = 0;
    bool isOut = false;

    if (e.mods.isPopupMenu())
    {
        if (hitJack (world, id, port, isOut))
        {
            showJackMenu (id, port, isOut);
        }
        else
        {
            int cable = -1;
            if (hitCable (world, cable))
            {
                model.cables.erase (model.cables.begin() + cable);
                refreshConnections();
                commit();
                repaint();
                return;
            }

            for (auto it = nodes.rbegin(); it != nodes.rend(); ++it)
                if (it->bounds.contains (world))
                {
                    showModuleMenu (it->id);
                    return;
                }

            showCanvasMenu (world);
        }
        return;
    }

    // 1. jacks
    if (hitJack (world, id, port, isOut))
    {
        if (! isOut)
        {
            // unplug an existing cable and pick it up from its source
            for (int i = (int) model.cables.size() - 1; i >= 0; --i)
            {
                const auto& c = model.cables[(size_t) i];
                if (c.dstId == id && c.dstPort == port)
                {
                    cableSrcId = c.srcId;
                    cableSrcPort = c.srcPort;
                    cableFromOutput = true;
                    cableDrag = true;
                    cableCursor = world;
                    model.cables.erase (model.cables.begin() + i);
                    refreshConnections();
                    commit();
                    repaint();
                    return;
                }
            }
        }

        cableSrcId = id;
        cableSrcPort = port;
        cableFromOutput = isOut;
        cableDrag = true;
        cableCursor = world;
        repaint();
        return;
    }

    // 2. parameters
    for (auto it = nodes.rbegin(); it != nodes.rend(); ++it)
    {
        auto& v = *it;
        for (int i = 0; i < (int) v.desc->params.size() && i < kMaxParams; ++i)
        {
            if (v.knobs[i].getDistanceFrom (world) < 17.0f)
            {
                dragParamId = v.id;
                dragParamIndex = i;
                dragParamStart = v.values[(size_t) i];
                dragParamNorm = theme::valueToNorm (v.desc->params[(size_t) i], dragParamStart);
                repaint();
                return;
            }
        }
    }

    // 3. move module
    for (auto it = nodes.rbegin(); it != nodes.rend(); ++it)
    {
        auto& v = *it;
        if (v.bounds.contains (world))
        {
            dragModuleId = v.id;
            dragOffset = world - juce::Point<float> (v.x, v.y);

            // raise to front
            const int index = (int) nodes.size() - 1 - (int) (it - nodes.rbegin());
            const NodeView copy = v;
            nodes.erase (nodes.begin() + index);
            nodes.push_back (copy);
            repaint();
            return;
        }
    }

    // 4. pan
    panning = true;
    panStart = pan;
    panMouseStart = e.position;
}

void PatchCanvas::mouseDrag (const juce::MouseEvent& e)
{
    const auto world = toWorld (e.position);

    if (cableDrag)
    {
        cableCursor = world;
        repaint();
        return;
    }

    if (dragParamId >= 0)
    {
        auto* v = findNode (dragParamId);
        if (v == nullptr) return;

        const ParamSpec& spec = v->desc->params[(size_t) dragParamIndex];
        const float sensitivity = e.mods.isShiftDown() ? 0.08f : 0.42f;
        float norm = dragParamNorm + (float) (-e.getDistanceFromDragStartY()) / 220.0f * sensitivity * 2.0f;
        norm = juce::jlimit (0.0f, 1.0f, norm);

        if (spec.steps > 1)
        {
            const float stepNorm = 1.0f / (float) (spec.steps - 1);
            norm = std::round (norm / stepNorm) * stepNorm;
        }

        const float value = theme::normToValue (spec, norm);
        v->values[(size_t) dragParamIndex] = value;

        if (auto* m = model.findModule (dragParamId))
            m->params[(size_t) dragParamIndex] = value;

        processor.setParamValue (dragParamId, dragParamIndex, value);
        repaint();
        return;
    }

    if (dragModuleId >= 0)
    {
        auto* v = findNode (dragModuleId);
        if (v == nullptr) return;

        float nx = juce::jlimit (0.0f, 6000.0f, world.x - dragOffset.x);
        float ny = juce::jlimit (0.0f, 4000.0f, world.y - dragOffset.y);
        nx = std::round (nx / 4.0f) * 4.0f;
        ny = std::round (ny / 4.0f) * 4.0f;

        v->x = nx;
        v->y = ny;
        rebuildView (*v);

        if (auto* m = model.findModule (dragModuleId))
        {
            m->x = nx;
            m->y = ny;
        }
        repaint();
        return;
    }

    if (panning)
    {
        pan = panStart + (e.position - panMouseStart);
        repaint();
    }
}

void PatchCanvas::mouseUp (const juce::MouseEvent& e)
{
    const auto world = toWorld (e.position);

    if (cableDrag)
    {
        int id = 0, port = 0;
        bool isOut = false;
        if (hitJack (world, id, port, isOut) && isOut != cableFromOutput)
        {
            PatchCable c;
            if (cableFromOutput)
            {
                c.srcId = cableSrcId; c.srcPort = cableSrcPort;
                c.dstId = id; c.dstPort = port;
            }
            else
            {
                c.srcId = id; c.srcPort = port;
                c.dstId = cableSrcId; c.dstPort = cableSrcPort;
            }

            bool duplicate = false;
            for (auto& existing : model.cables)
                if (existing.srcId == c.srcId && existing.srcPort == c.srcPort
                    && existing.dstId == c.dstId && existing.dstPort == c.dstPort)
                    duplicate = true;

            if (! duplicate)
            {
                model.cables.push_back (c);
                refreshConnections();
                commit();
            }
        }

        cableDrag = false;
        cableSrcId = -1;
        repaint();
        return;
    }

    if (dragParamId >= 0)
    {
        commit();
        dragParamId = -1;
        dragParamIndex = -1;
    }

    if (dragModuleId >= 0)
    {
        commit();
        dragModuleId = -1;
    }

    panning = false;
}

void PatchCanvas::mouseMove (const juce::MouseEvent& e)
{
    const auto world = toWorld (e.position);
    int id = 0, port = 0;
    bool isOut = false;

    int newHoverCable = -1;
    if (! hitJack (world, id, port, isOut))
        hitCable (world, newHoverCable);

    bool changed = (newHoverCable != hoverCable);

    hoverCable = newHoverCable;
    hoverJackId = (newHoverCable < 0 && id != 0) ? id : -1;
    hoverJackPort = port;
    hoverJackIsOutput = isOut;

    int newParamId = -1, newParamIndex = -1;
    if (hoverJackId < 0)
    {
        for (auto it = nodes.rbegin(); it != nodes.rend(); ++it)
        {
            auto& v = *it;
            for (int i = 0; i < (int) v.desc->params.size() && i < kMaxParams; ++i)
                if (v.knobs[i].getDistanceFrom (world) < 17.0f)
                {
                    newParamId = v.id;
                    newParamIndex = i;
                    break;
                }
            if (newParamId >= 0) break;
        }
    }

    if (newParamId != hoverParamId || newParamIndex != hoverParamIndex)
        changed = true;

    hoverParamId = newParamId;
    hoverParamIndex = newParamIndex;

    if (changed)
        repaint();
}

void PatchCanvas::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    if (e.mods.isShiftDown())
    {
        pan += juce::Point<float> (wheel.deltaY * 300.0f, 0.0f);
        repaint();
        return;
    }

    const float oldZoom = zoom;
    const float factor = std::pow (1.15f, wheel.deltaY * 3.0f);
    zoom = juce::jlimit (0.35f, 2.4f, zoom * factor);
    if (juce::approximatelyEqual (zoom, oldZoom))
        return;

    const auto before = toWorld (e.position);
    pan = e.position - before * zoom;
    repaint();
}

// ---------------------------------------------------------------------------
// Explicit selectable (not in the header's private section) helpers
// ---------------------------------------------------------------------------
void PatchCanvas::commit()
{
    processor.commitPatch (model);
    if (onModelChanged)
        onModelChanged();
}

void PatchCanvas::addModuleAt (const juce::String& type, juce::Point<float> worldPos)
{
    const auto* desc = Registry::find (type);
    if (desc == nullptr)
        return;

    PatchModule m;
    m.id = model.nextFreeId();
    m.type = type;
    m.x = juce::jmax (0.0f, worldPos.x - 70.0f);
    m.y = juce::jmax (0.0f, worldPos.y - 12.0f);
    m.params.fill (0.0f);
    for (size_t i = 0; i < desc->params.size(); ++i)
        m.params[i] = desc->params[i].def;

    model.modules.push_back (m);

    NodeView v;
    v.id = m.id;
    v.desc = desc;
    v.x = m.x;
    v.y = m.y;
    v.values = m.params;
    rebuildView (v);
    nodes.push_back (v);

    for (size_t i = 0; i < desc->params.size(); ++i)
        processor.setParamValue (m.id, (int) i, m.params[i]);

    commit();
    repaint();
}

void PatchCanvas::deleteModule (int id)
{
    model.modules.erase (std::remove_if (model.modules.begin(), model.modules.end(),
                                         [id] (const PatchModule& m) { return m.id == id; }),
                         model.modules.end());
    model.cables.erase (std::remove_if (model.cables.begin(), model.cables.end(),
                                        [id] (const PatchCable& c)
                                        { return c.srcId == id || c.dstId == id; }),
                        model.cables.end());
    rebuildViews();
    commit();
    repaint();
}

void PatchCanvas::showAddMenu (juce::Point<float> worldPos)
{
    juce::PopupMenu menu;
    const auto cats = Registry::categories();
    int index = 1;

    for (auto& cat : cats)
    {
        juce::PopupMenu sub;
        for (auto& d : Registry::modules())
        {
            if (juce::String (d.category) != cat) continue;
            sub.addItem (index, d.name);
            ++index;
        }
        menu.addSubMenu (cat, sub);
    }

    auto sp = juce::Component::SafePointer<PatchCanvas> (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this),
                        [sp, worldPos] (int result)
                        {
                            if (sp == nullptr || result <= 0) return;
                            const auto& mods = Registry::modules();
                            const int i = result - 1;
                            if (i >= 0 && i < (int) mods.size())
                                sp->addModuleAt (mods[(size_t) i].id, worldPos);
                        });
}

void PatchCanvas::showCanvasMenu (juce::Point<float> worldPos)
{
    juce::PopupMenu menu;
    const auto cats = Registry::categories();
    int index = 1001;

    juce::PopupMenu add;
    for (auto& cat : cats)
    {
        juce::PopupMenu sub;
        for (auto& d : Registry::modules())
        {
            if (juce::String (d.category) != cat) continue;
            sub.addItem (index, d.name);
            ++index;
        }
        add.addSubMenu (cat, sub);
    }
    menu.addSubMenu ("Add module", add);
    menu.addSeparator();
    menu.addItem (1, "Fit view");
    menu.addItem (2, "Reset view (100%)");
    menu.addSeparator();
    menu.addItem (3, "Clear patch");

    auto sp = juce::Component::SafePointer<PatchCanvas> (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this),
                        [sp, worldPos] (int result)
                        {
                            if (sp == nullptr || result == 0) return;
                            if (result >= 1001)
                            {
                                const auto& mods = Registry::modules();
                                const int i = result - 1001;
                                if (i >= 0 && i < (int) mods.size())
                                    sp->addModuleAt (mods[(size_t) i].id, worldPos);
                            }
                            else if (result == 1)
                            {
                                sp->fitView();
                            }
                            else if (result == 2)
                            {
                                sp->zoom = 1.0f;
                                sp->pan = { 16.0f, 16.0f };
                                sp->repaint();
                            }
                            else if (result == 3)
                            {
                                sp->loadPatch (PatchSpec(), true);
                            }
                        });
}

void PatchCanvas::showModuleMenu (int id)
{
    auto* v = findNode (id);
    if (v == nullptr) return;

    juce::PopupMenu menu;
    menu.addSectionHeader (v->desc->name);
    menu.addItem (1, "Reset parameters");
    menu.addItem (2, "Delete module");

    auto sp = juce::Component::SafePointer<PatchCanvas> (this);
    const juce::String type = v->desc->id;

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this),
                        [sp, id, type] (int result)
                        {
                            if (sp == nullptr) return;
                            if (result == 1)
                            {
                                auto* view = sp->findNode (id);
                                const auto* d = Registry::find (type);
                                if (view == nullptr || d == nullptr) return;
                                for (size_t i = 0; i < d->params.size(); ++i)
                                {
                                    view->values[i] = d->params[i].def;
                                    if (auto* m = sp->model.findModule (id))
                                        m->params[i] = d->params[i].def;
                                    sp->processor.setParamValue (id, (int) i, d->params[i].def);
                                }
                                sp->commit();
                                sp->repaint();
                            }
                            else if (result == 2)
                            {
                                sp->deleteModule (id);
                            }
                        });
}

void PatchCanvas::showJackMenu (int id, int port, bool isOutput)
{
    juce::PopupMenu menu;
    auto* v = findNode (id);
    if (v == nullptr) return;

    const juce::String portName = isOutput ? v->desc->outs[(size_t) port].name
                                           : v->desc->ins[(size_t) port].name;
    menu.addSectionHeader (juce::String (v->desc->name) + " · " + portName);

    int count = 0;
    for (auto& c : model.cables)
        if ((isOutput && c.srcId == id && c.srcPort == port)
            || (! isOutput && c.dstId == id && c.dstPort == port))
            ++count;

    if (count == 0)
        menu.addItem (1, "No connections");
    else
        menu.addItem (2, "Disconnect " + juce::String (count) + " cable(s)");

    auto sp = juce::Component::SafePointer<PatchCanvas> (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this),
                        [sp, id, port, isOutput] (int result)
                        {
                            if (sp == nullptr || result != 2) return;
                            auto& cables = sp->model.cables;
                            cables.erase (std::remove_if (cables.begin(), cables.end(),
                                                          [id, port, isOutput] (const PatchCable& c)
                                                          {
                                                              return isOutput ? (c.srcId == id && c.srcPort == port)
                                                                              : (c.dstId == id && c.dstPort == port);
                                                          }),
                                          cables.end());
                            sp->refreshConnections();
                            sp->commit();
                            sp->repaint();
                        });
}

void PatchCanvas::fitView()
{
    if (nodes.empty())
    {
        zoom = 1.0f;
        pan = { 16.0f, 16.0f };
        repaint();
        return;
    }

    juce::Rectangle<float> box = nodes.front().bounds;
    for (auto& v : nodes)
        box = box.getUnion (v.bounds);

    box = box.expanded (30.0f);
    const float zx = (float) getWidth() / juce::jmax (1.0f, box.getWidth());
    const float zy = (float) getHeight() / juce::jmax (1.0f, box.getHeight());
    zoom = juce::jlimit (0.35f, 1.6f, juce::jmin (zx, zy));
    pan = { (float) getWidth() * 0.5f - box.getCentreX() * zoom,
            (float) getHeight() * 0.5f - box.getCentreY() * zoom };
    repaint();
}

void PatchCanvas::openAddMenu()
{
    showAddMenu (toWorld ({ (float) getWidth() * 0.5f, (float) getHeight() * 0.5f }));
}

} // namespace loom
