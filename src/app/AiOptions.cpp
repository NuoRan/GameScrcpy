#include "AiOptions.h"

#include <QStringList>

namespace gs::app {

using namespace Qt::StringLiterals;

QString aiContextName(bool longContext)
{
    return longContext ? u"1M"_s : u"128K"_s;
}

QVariantMap aiModelOptions(const AiModelTraits& traits, const QString& model)
{
    QVariantMap options{{u"model"_s, model}};
    if (model.trimmed().isEmpty()) {
        return options;
    }
    if (traits.think || traits.alwaysThinks) {
        options.insert(u"think"_s, traits.think);
        options.insert(u"alwaysThinks"_s, traits.alwaysThinks);
    }
    if (!traits.efforts.isEmpty()) {
        QStringList efforts{u"auto"_s};
        efforts.append(traits.efforts);
        options.insert(u"efforts"_s, efforts);
        options.insert(u"thinkingEffort"_s, traits.thinkingEffort);
        options.insert(u"topEffortsThink"_s, traits.topEffortsThink);
    }
    if (traits.longContext || traits.millionContext) {
        options.insert(u"contexts"_s, QStringList{aiContextName(false), aiContextName(true)});
        options.insert(u"millionContext"_s, traits.millionContext);
    }
    return options;
}

}