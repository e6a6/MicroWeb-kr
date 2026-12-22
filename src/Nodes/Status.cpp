#include "Status.h"
#include "../Memory/Memory.h"
#include "../DataPack.h"
#include "../App.h"
#include "../Interface.h"
#include "../Draw/Surface.h"
#include "../Hangul.h"
#include "../HanIME.h"

StatusBarNode::Data* StatusBarNode::Construct(Allocator& allocator)
{
	return allocator.Alloc<StatusBarNode::Data>();
}

void StatusBarNode::Draw(DrawContext& context, Node* node)
{
	StatusBarNode::Data* data = static_cast<StatusBarNode::Data*>(node);

	Font* font = node->GetStyleFont();
	uint8_t textColour = Platform::video->colourScheme.textColour;
	uint8_t clearColour = Platform::video->colourScheme.pageColour;
	context.surface->HLine(context, node->anchor.x, node->anchor.y, node->size.x, textColour);
	context.surface->FillRect(context, node->anchor.x, node->anchor.y + 1, node->size.x, node->size.y - 1, clearColour);

	DrawContext messageContext = context;

	if (Hangul::config.enabled && data->indicatorWidth > 0)
	{
		// Input mode at the right end, Hangul or English, centred in a box under the scroll bar
		char indicator[4];
		if (!HangulInput::IsHangulMode() || !Hangul::EncodeUnicode(0xd55c, indicator))
		{
			strcpy(indicator, "A");
		}
		int lineX = node->anchor.x + node->size.x - data->indicatorWidth;
		int boxWidth = data->indicatorWidth - 1;
		int x = lineX + 1 + (boxWidth - font->CalculateWidth(indicator, node->GetStyle().fontStyle)) / 2;
		if (x < lineX + 1)
		{
			x = lineX + 1;
		}
		context.surface->VLine(context, lineX, node->anchor.y + 1, node->size.y - 1, textColour);
		context.surface->DrawString(context, font, indicator, x, node->anchor.y + 1, textColour, node->GetStyle().fontStyle);
		messageContext.clipRight = lineX - 1;
	}

	const char* message = data->messages[1].HasMessage() ? data->messages[1].message : data->messages[0].message;
	messageContext.surface->DrawString(messageContext, font, message, node->anchor.x + 1, node->anchor.y + 1, textColour, node->GetStyle().fontStyle);
}

void StatusBarNode::SetStatus(Node* node, const char* message, StatusType type)
{
	StatusBarNode::Data* data = static_cast<StatusBarNode::Data*>(node);

	if (message)
	{
		if (strncmp(message, data->messages[type].message, MAX_STATUS_BAR_MESSAGE_LENGTH))
		{
			char* text = data->messages[type].message;
			strncpy(text, message, MAX_STATUS_BAR_MESSAGE_LENGTH);
			if (text[MAX_STATUS_BAR_MESSAGE_LENGTH - 1])
			{
				// Cut short, so it runs on into the dots at the end of the buffer. Turn any part
				// of a Hangul character left before them into dots too
				text[MAX_STATUS_BAR_MESSAGE_LENGTH] = '\0';
				Hangul::TrimPartialChar(text);
				for (int n = (int)strlen(text); n <= MAX_STATUS_BAR_MESSAGE_LENGTH; n++)
				{
					text[n] = '.';
				}
			}
			node->Redraw();
		}
	}
	else
	{
		if (data->messages[type].HasMessage())
		{
			data->messages[type].Clear();
			node->Redraw();
		}
	}
}
