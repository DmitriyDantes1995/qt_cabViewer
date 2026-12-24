#pragma once

#include <QCoreApplication>
#include <functional>
#include <vector>

// Captions of permanent controls created by hand, equivalent to uic's retranslateUi.
// Dynamic content (models, current values, drafts) stays with its owning widget.
class UiTexts
{
public:
    explicit UiTexts(const QMetaObject& context) : m_context(context) {}

    void bind(std::function<void()> apply)
    {
        apply();
        m_entries.push_back(std::move(apply));
    }

    template<typename T>
    T* caption(T* control, const char* source)
    {
        bind([this, control, source] {
            control->setText(QCoreApplication::translate(m_context.className(), source));
        });
        return control;
    }

    void refresh() const
    {
        for (const auto& apply : m_entries)
            apply();
    }

private:
    const QMetaObject& m_context;
    std::vector<std::function<void()>> m_entries;
};
