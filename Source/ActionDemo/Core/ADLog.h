#pragma once

#include "CoreMinimal.h"
#include "Logging/LogMacros.h"

/** 项目统一日志类别；新代码一律使用本类别，不使用引擎临时类别。 */
ACTIONDEMO_API DECLARE_LOG_CATEGORY_EXTERN(LogActionDemo, Log, All);
