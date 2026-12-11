#include "PluginEditor.h"

using namespace juce;

static const Colour kBlack  (0xff0a0a0a);
static const Colour kWhite  (0xfff2f2f2);
static const Colour kGrey   (0xff8a8a8a);
static const Colour kDark   (0xff2a2a2a);

MinimalLookAndFeel::MinimalLookAndFeel()
{
    setColour (ComboBox::backgroundColourId, kBlack);
    setColour (ComboBox::outlineColourId, kGrey);
    setColour (ComboBox::textColourId, kWhite);
    setColour (ComboBox::arrowColourId, kGrey);
    setColour (PopupMenu::backgroundColourId, kBlack);
    setColour (PopupMenu::textColourId, kWhite);
    setColour (PopupMenu::highlightedBackgroundColourId, kWhite);
    setColour (PopupMenu::highlightedTextColourId, kBlack);
    setColour (Label::textColourId, kGrey);
}

Font MinimalLookAndFeel::getComboBoxFont (ComboBox&)
{
    return Font (FontOptions (16.0f));
}

void MinimalLookAndFeel::drawComboBox (Graphics& g, int width, int height, bool,
                                       int, int, int, int, ComboBox& box)
{
    auto r = Rectangle<float> (0.0f, 0.0f, (float) width, (float) height).reduced (0.5f);
    g.setColour (box.findColour (ComboBox::backgroundColourId));
    g.fillRect (r);
    g.setColour (box.findColour (ComboBox::outlineColourId));
    g.drawRect (r, 1.0f);

    Path p;
    const float cx = (float) width - 16.0f, cy = (float) height * 0.5f;
    p.addTriangle (cx - 4.0f, cy - 2.0f, cx + 4.0f, cy - 2.0f, cx, cy + 3.0f);
    g.setColour (box.findColour (ComboBox::arrowColourId));
    g.fillPath (p);
}

void MinimalLookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int width, int height,
                                           float pos, float startAngle, float endAngle, Slider& s)
{
    auto bounds = Rectangle<float> ((float) x, (float) y, (float) width, (float) height).reduced (8.0f);
    const float radius = jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto centre = bounds.getCentre();
    const float thickness = 3.0f;
    const float arcR = radius - thickness * 0.5f;
    const float angle = startAngle + pos * (endAngle - startAngle);

    // pista gris
    Path track;
    track.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, startAngle, endAngle, true);
    g.setColour (kDark);
    g.strokePath (track, PathStrokeType (thickness, PathStrokeType::curved, PathStrokeType::rounded));

    // valor en blanco
    Path value;
    value.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, startAngle, angle, true);
    g.setColour (kWhite);
    g.strokePath (value, PathStrokeType (thickness, PathStrokeType::curved, PathStrokeType::rounded));

    // perilla
    g.setColour (kBlack);
    g.fillEllipse (Rectangle<float> (arcR * 1.5f, arcR * 1.5f).withCentre (centre));
    g.setColour (kGrey);
    g.drawEllipse (Rectangle<float> (arcR * 1.5f, arcR * 1.5f).withCentre (centre), 1.0f);

    // marca
    const float innerR = arcR * 0.75f * 0.55f, outerR = arcR * 0.75f * 0.95f;
    Line<float> mark (centre.x + innerR * std::sin (angle), centre.y - innerR * std::cos (angle),
                      centre.x + outerR * std::sin (angle), centre.y - outerR * std::cos (angle));
    g.setColour (kWhite);
    g.drawLine (mark, 2.0f);

    // numero
    g.setColour (kWhite);
    g.setFont (Font (FontOptions ((float) jmax (12, (int) (radius * 0.22f)))));
    g.drawText (s.getTextFromValue (s.getValue()),
                Rectangle<float> (arcR * 1.4f, 20.0f).withCentre ({ centre.x, centre.y + arcR * 0.45f }),
                Justification::centred);
}

// ---------------------------------------------------------------------------
HennyMoodAudioProcessorEditor::HennyMoodAudioProcessorEditor (HennyMoodAudioProcessor& p)
    : AudioProcessorEditor (&p), processor (p)
{
    setLookAndFeel (&lnf);

    setupKnob (mixSlider);
    setupKnob (tuneSlider);
    mixSlider.setTextValueSuffix ("%");
    tuneSlider.setTextValueSuffix ("%");

    keyBox.addItemList (HennyMoodAudioProcessor::getKeyNames(), 1);
    scaleBox.addItemList (StringArray { "Minor", "Major" }, 1);
    keyBox.setJustificationType (Justification::centred);
    scaleBox.setJustificationType (Justification::centred);

    setupLabel (mixLabel, "MIX");
    setupLabel (tuneLabel, "TUNE");
    setupLabel (keyLabel, "KEY");
    setupLabel (scaleLabel, "INPUT TYPE");

    addAndMakeVisible (mixSlider);
    addAndMakeVisible (tuneSlider);
    addAndMakeVisible (keyBox);
    addAndMakeVisible (scaleBox);

    mixAttach   = std::make_unique<SliderAttach> (p.apvts, "mix", mixSlider);
    tuneAttach  = std::make_unique<SliderAttach> (p.apvts, "tune", tuneSlider);
    keyAttach   = std::make_unique<ComboAttach> (p.apvts, "key", keyBox);
    scaleAttach = std::make_unique<ComboAttach> (p.apvts, "scale", scaleBox);

    setSize (520, 440);
}

HennyMoodAudioProcessorEditor::~HennyMoodAudioProcessorEditor()
{
    setLookAndFeel (nullptr);
}

void HennyMoodAudioProcessorEditor::setupLabel (Label& l, const String& text)
{
    l.setText (text, dontSendNotification);
    l.setJustificationType (Justification::centred);
    l.setFont (Font (FontOptions (13.0f)));
    l.setColour (Label::textColourId, kGrey);
    addAndMakeVisible (l);
}

void HennyMoodAudioProcessorEditor::setupKnob (Slider& s)
{
    s.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    s.setRotaryParameters (degreesToRadians (225.0f), degreesToRadians (495.0f), true);
    s.setNumDecimalPlacesToDisplay (0);
}

void HennyMoodAudioProcessorEditor::paint (Graphics& g)
{
    g.fillAll (kBlack);

    g.setColour (kWhite);
    g.setFont (Font (FontOptions (34.0f, Font::bold)));
    g.drawText ("HENNYMOOD", getLocalBounds().removeFromTop (80), Justification::centred);

    g.setColour (kDark);
    g.drawHorizontalLine (78, 40.0f, (float) getWidth() - 40.0f);
}

void HennyMoodAudioProcessorEditor::resized()
{
    auto area = getLocalBounds();
    area.removeFromTop (90);

    // MIX arriba al centro
    auto mixArea = area.removeFromTop (190);
    mixSlider.setBounds (mixArea.removeFromTop (160).withSizeKeepingCentre (160, 160));
    mixLabel.setBounds (mixArea.withSizeKeepingCentre (120, 24));

    area.removeFromTop (10);

    // Fila de abajo: KEY | TUNE | INPUT TYPE
    area = area.reduced (30, 0);
    const int colW = area.getWidth() / 3;
    auto left   = area.removeFromLeft (colW);
    auto middle = area.removeFromLeft (colW);
    auto right  = area;

    keyLabel.setBounds (left.removeFromTop (24));
    keyBox.setBounds (left.removeFromTop (36).reduced (12, 0));

    scaleLabel.setBounds (right.removeFromTop (24));
    scaleBox.setBounds (right.removeFromTop (36).reduced (12, 0));

    tuneSlider.setBounds (middle.removeFromTop (100).withSizeKeepingCentre (100, 100));
    tuneLabel.setBounds (middle.removeFromTop (24));
}
