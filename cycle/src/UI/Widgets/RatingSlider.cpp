
#include "RatingSlider.h"
#include "../Dialogs/PresetPage.h"
#include "../Presentation/PresetBrowserJucePainter.h"

RatingSlider::RatingSlider(float rating, int row, PresetPage* page) : rating(rating), row(row), page(page) {
    setRepaintsOnMouseActivity(true);
}

void RatingSlider::paint(Graphics& g) {
    PresetBrowserJucePainter::rating(g, PresetBrowserPresentation::rating(getWidth(), getHeight(), rating));
}

void RatingSlider::resized() {
}

void RatingSlider::setRating(float rating) {
    this->rating = rating;
}

void RatingSlider::setRow(int row) {
    this->row = row;
}

void RatingSlider::mouseDown(const MouseEvent& e) {
    rating = jlimit(0.f, 10.f, 10.f * e.x / float(getWidth()));
}

void RatingSlider::mouseDrag(const MouseEvent& e) {
    rating = jlimit(0.f, 10.f, 10.f * e.x / float(getWidth()));
    repaint();
}

void RatingSlider::mouseUp(const MouseEvent& e) {
    page->ratingChanged(rating, row);
}

