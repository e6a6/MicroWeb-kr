#include "Field.h"
#include "../DataPack.h"
#include "../Draw/Surface.h"
#include "../Memory/Memory.h"
#include "../Layout.h"
#include "../Platform.h"
#include "../KeyCodes.h"
#include "../App.h"
#include "../Hangul.h"

#define PASSWORD_CHARACTER '\x95'
#define PASSWORD_CHARACTER_STRING "\x95"

#define LEFT_PADDING 4

void TextFieldNode::Draw(DrawContext& context, Node* node)
{
	TextFieldNode::Data* data = static_cast<TextFieldNode::Data*>(node);

	Font* font = node->GetStyleFont();
	uint8_t textColour = Platform::video->colourScheme.textColour;
	uint8_t buttonOutlineColour = Platform::video->colourScheme.textColour;
	uint8_t clearColour = Platform::video->colourScheme.pageColour;
	context.surface->FillRect(context, node->anchor.x + 1, node->anchor.y + 1, node->size.x - 2, node->size.y - 2, clearColour);
	context.surface->HLine(context, node->anchor.x + 1, node->anchor.y, node->size.x - 2, buttonOutlineColour);
	context.surface->HLine(context, node->anchor.x + 1, node->anchor.y + node->size.y - 1, node->size.x - 2, buttonOutlineColour);
	context.surface->VLine(context, node->anchor.x, node->anchor.y + 1, node->size.y - 2, buttonOutlineColour);
	context.surface->VLine(context, node->anchor.x + node->size.x - 1, node->anchor.y + 1, node->size.y - 2, buttonOutlineColour);

	DrawContext subContext = context;
	subContext.clipRight = node->anchor.x + node->size.x - 2;

	if (node == App::Get().ui.GetFocusedNode())
	{
		if (data->isPassword)
		{
			DrawPasswordString(subContext, font, data->buffer + shiftPosition, node->anchor.x + LEFT_PADDING, node->anchor.y + 2, textColour);
		}
		else
		{
			subContext.surface->DrawString(subContext, font, data->buffer + shiftPosition, node->anchor.x + LEFT_PADDING, node->anchor.y + 2, textColour, node->GetStyle().fontStyle);
		}

		if (selectionLength > 0)
		{
			DrawSelection(subContext, node);
		}
		else
		{
			DrawCursor(context, node);
		}

		context.surface->HLine(context, node->anchor.x + 1, node->anchor.y + 1, node->size.x - 2, buttonOutlineColour);
		context.surface->HLine(context, node->anchor.x + 1, node->anchor.y + node->size.y - 2, node->size.x - 2, buttonOutlineColour);
		context.surface->VLine(context, node->anchor.x + 1, node->anchor.y + 1, node->size.y - 2, buttonOutlineColour);
		context.surface->VLine(context, node->anchor.x + node->size.x - 2, node->anchor.y + 1, node->size.y - 2, buttonOutlineColour);
	}
	else
	{
		if (data->isPassword)
		{
			DrawPasswordString(subContext, font, data->buffer, node->anchor.x + LEFT_PADDING, node->anchor.y + 2, textColour);
		}
		else
		{
			subContext.surface->DrawString(subContext, font, data->buffer, node->anchor.x + LEFT_PADDING, node->anchor.y + 2, textColour, node->GetStyle().fontStyle);
		}
	}
}

void TextFieldNode::DrawHighlight(Node* node, uint8_t colour)
{
	DrawContext context;
	App::Get().pageRenderer.GenerateDrawContext(context, node);

	Platform::input->HideMouse();
	context.surface->HLine(context, node->anchor.x + 1, node->anchor.y + 1, node->size.x - 2, colour);
	context.surface->HLine(context, node->anchor.x + 1, node->anchor.y + node->size.y - 2, node->size.x - 2, colour);
	context.surface->VLine(context, node->anchor.x + 1, node->anchor.y + 1, node->size.y - 2, colour);
	context.surface->VLine(context, node->anchor.x + node->size.x - 2, node->anchor.y + 1, node->size.y - 2, colour);
	Platform::input->ShowMouse();
}

void TextFieldNode::DrawPasswordString(DrawContext& context, Font* font, const char* str, int x, int y, uint8_t colour)
{
	int glyphWidth = font->GetGlyphWidth(PASSWORD_CHARACTER);
	while (*str)
	{
		context.surface->DrawString(context, font, PASSWORD_CHARACTER_STRING, x, y, colour);
		x += glyphWidth;
		str += Hangul::CharLength(str);
	}
}

TextFieldNode::Data* TextFieldNode::Construct(Allocator& allocator, const char* inValue, NodeCallbackFunction onSubmit)
{
	char* buffer = (char*) allocator.Allocate(DEFAULT_TEXT_FIELD_BUFFER_SIZE);
	if (!buffer)
	{
		return nullptr;
	}

	TextFieldNode::Data* data = allocator.Alloc<TextFieldNode::Data>(buffer, DEFAULT_TEXT_FIELD_BUFFER_SIZE, onSubmit);
	if (data)
	{
		if (inValue)
		{
			strncpy(buffer, inValue, DEFAULT_TEXT_FIELD_BUFFER_SIZE);
			buffer[DEFAULT_TEXT_FIELD_BUFFER_SIZE - 1] = '\0';
			Hangul::TrimPartialChar(buffer);
		}
		else
		{
			buffer[0] = '\0';
		}
		return data;
	}

	return nullptr;
}

TextFieldNode::Data* TextFieldNode::Construct(Allocator& allocator, char* buffer, int bufferLength, NodeCallbackFunction onSubmit)
{
	return allocator.Alloc<TextFieldNode::Data>(buffer, bufferLength, onSubmit);
}

void TextFieldNode::GenerateLayout(Layout& layout, Node* node)
{
	TextFieldNode::Data* data = static_cast<TextFieldNode::Data*>(node);
	Font* font = node->GetStyleFont();

	if (data->explicitWidth.IsSet())
	{
		node->size.x = layout.CalculateWidth(data->explicitWidth);
	}
	else
	{
		node->size.x = Platform::video->screenWidth / 3;
	}
	node->size.y = font->glyphHeight + 4;

	if (layout.MaxAvailableWidth() < node->size.x)
	{
		node->size.x = layout.MaxAvailableWidth();
	}

	if (layout.AvailableWidth() < node->size.x)
	{
		layout.BreakNewLine();
	}

	node->anchor = layout.GetCursor(node->size.y);
	layout.ProgressCursor(node, node->size.x, node->size.y);
}

bool TextFieldNode::HandleEvent(Node* node, const Event& event)
{
	TextFieldNode::Data* data = static_cast<TextFieldNode::Data*>(node);
	DrawContext context;
	App::Get().pageRenderer.GenerateDrawContext(context, node);

	switch (event.type)
	{
	case Event::Focus:
		composer.Reset();
		composeLength = 0;
		shiftPosition = 0;
		ShiftIntoView(node);

		if (App::Get().ui.IsInterfaceNode(node) && strlen(data->buffer) > 0)
		{
			// This is the address bar
			cursorPosition = (int)strlen(data->buffer);
			selectionStartPosition = 0;
			selectionLength = cursorPosition;
			DrawSelection(context, node);
		}
		else
		{
			selectionStartPosition = selectionLength = 0;
			cursorPosition = pickedPosition != -1 ? pickedPosition : (int)strlen(data->buffer);
			DrawCursor(context, node);
		}
		DrawHighlight(node, Platform::video->colourScheme.textColour);
		return true;
	case Event::Unfocus:
		CommitComposition(node);
		pickedPosition = -1;
		if (shiftPosition > 0)
		{
			shiftPosition = 0;
			selectionLength = 0;
			cursorPosition = -1;
			node->Redraw();
		}
		else
		{
			if (selectionLength > 0)
			{
				DrawSelection(context, node);
			}
			else
			{
				DrawCursor(context, node);
			}
		}
		DrawHighlight(node, Platform::video->colourScheme.pageColour);
		return true;
	case Event::MouseClick:
		pickedPosition = PickPosition(node, event.x, event.y);
		if (App::Get().ui.GetFocusedNode() != node)
		{
			App::Get().ui.FocusNode(node);
		}
		else
		{
			CommitComposition(node);
			ClearSelection(node);
			MoveCursorPosition(node, pickedPosition);
		}
		break;
	case Event::MouseDrag:
		if(pickedPosition != -1)
		{
			CommitComposition(node);
			int releasedPickPosition = PickPosition(node, event.x, event.y);
			if (pickedPosition != releasedPickPosition)
			{
				if (selectionLength > 0)
				{
					DrawSelection(context, node);
				}
				else
				{
					DrawCursor(context, node);
				}

				if (pickedPosition > releasedPickPosition)
				{
					selectionStartPosition = releasedPickPosition;
					selectionLength = pickedPosition - releasedPickPosition;
				}
				else
				{
					selectionStartPosition = pickedPosition;
					selectionLength = releasedPickPosition - pickedPosition;
				}

				DrawSelection(context, node);
			}
		}
		//cursorPosition = -1;
		break;
	case Event::KeyPress:
		pickedPosition = -1;
		if (HangulInput::IsHangulMode() && !data->isPassword && HandleHangulKey(node, event.key))
		{
			return true;
		}
		CommitComposition(node);

		if (event.key >= 32 && event.key < 128)
		{
			if (selectionLength > 0)
			{
				DeleteSelectionContents(node);
			}

			int len = (int)strlen(data->buffer);
			if (len + 1 < data->bufferSize)
			{
				for (int n = len; n >= cursorPosition; n--)
				{
					data->buffer[n + 1] = data->buffer[n];
				}
				data->buffer[cursorPosition] = (char)(event.key);
				MoveCursorPosition(node, cursorPosition + 1);
				RedrawModified(node, cursorPosition - 1);
			}
			ShiftIntoView(node);
			return true;
		}
		else if (event.key == KEYCODE_BACKSPACE)
		{
			if (selectionLength > 0)
			{
				DeleteSelectionContents(node);
			}
			else if (cursorPosition > 0)
			{
				int previous = Hangul::PreviousCharPosition(data->buffer, cursorPosition);
				memmove(data->buffer + previous, data->buffer + cursorPosition, strlen(data->buffer + cursorPosition) + 1);
				MoveCursorPosition(node, previous);
				RedrawModified(node, cursorPosition);
			}
			ShiftIntoView(node);
			return true;
		}
		else if (event.key == KEYCODE_DELETE)
		{
			int len = (int)strlen(data->buffer);
			if (selectionLength > 0)
			{
				DeleteSelectionContents(node);
			}
			else if (cursorPosition < len)
			{
				int charLength = Hangul::CharLength(data->buffer + cursorPosition);
				memmove(data->buffer + cursorPosition, data->buffer + cursorPosition + charLength, len - cursorPosition - charLength + 1);
				RedrawModified(node, cursorPosition);
			}
			ShiftIntoView(node);
			return true;
		}
		else if (event.key == KEYCODE_ENTER)
		{
			if (data->onSubmit)
			{
				data->onSubmit(node);
			}
			return true;
		}
		else if (event.key == KEYCODE_ARROW_LEFT)
		{
			if (selectionLength > 0)
			{
				ClearSelection(node);
			}
			else if (cursorPosition > 0)
			{
				MoveCursorPosition(node, Hangul::PreviousCharPosition(data->buffer, cursorPosition));
			}
			ShiftIntoView(node);
			return true;
		}
		else if (event.key == KEYCODE_ARROW_RIGHT)
		{
			if (selectionLength > 0)
			{
				ClearSelection(node);
			}
			else if (cursorPosition < strlen(data->buffer))
			{
				MoveCursorPosition(node, cursorPosition + Hangul::CharLength(data->buffer + cursorPosition));
			}
			ShiftIntoView(node);
			return true;
		}
		else if (event.key == KEYCODE_END)
		{
			if (selectionLength > 0)
			{
				ClearSelection(node);
			}
			else
			{
				MoveCursorPosition(node, (int)strlen(data->buffer));
			}
			ShiftIntoView(node);
			return true;
		}
		else if (event.key == KEYCODE_HOME)
		{
			if (selectionLength > 0)
			{
				ClearSelection(node);
			}
			else
			{
				MoveCursorPosition(node, 0);
			}
			ShiftIntoView(node);
			return true;
		}
		break;
	default:
		break;
	}

	return false;
}

int TextFieldNode::GetBufferPixelWidth(Node* node, int start, int end)
{
	TextFieldNode::Data* data = static_cast<TextFieldNode::Data*>(node);
	Font* font = node->GetStyleFont();
	int x = 0;

	// start is always the first byte of a character
	int n = start;
	while (n < end && data->buffer[n])
	{
		int length;
		int charWidth = font->GetCharWidth(data->buffer + n, length);

		x += data->isPassword ? font->GetGlyphWidth(PASSWORD_CHARACTER) : charWidth;
		n += length;
	}

	return x;
}

void TextFieldNode::DrawCursor(DrawContext& context, Node* node)
{
	if (cursorPosition < 0)
		return;

	TextFieldNode::Data* data = static_cast<TextFieldNode::Data*>(node);
	Font* font = node->GetStyleFont();

	int x = node->anchor.x + LEFT_PADDING;
	int height = font->glyphHeight;

	x += GetBufferPixelWidth(node, shiftPosition, cursorPosition);

	int right = node->anchor.x + node->size.x - 1;
	if (x >= right)
	{
		return;
	}

	int y = node->anchor.y + 2;

	// The syllable being composed is shown inverted in place of the cursor
	int width = 1;
	if (composeLength > 0)
	{
		width = GetBufferPixelWidth(node, cursorPosition, cursorPosition + composeLength);
		if (x + width > right - 1)
		{
			width = right - 1 - x;
		}
	}

	context.surface->InvertRect(context, x, y, width, height);
}

void TextFieldNode::MoveCursorPosition(Node* node, int newPosition)
{
	Platform::input->HideMouse();

	DrawContext context;
	App::Get().pageRenderer.GenerateDrawContext(context, node);
	DrawCursor(context, node);
	cursorPosition = newPosition;
	DrawCursor(context, node);

	Platform::input->ShowMouse();
}

void TextFieldNode::DrawSelection(DrawContext& context, Node* node)
{
	TextFieldNode::Data* data = static_cast<TextFieldNode::Data*>(node);

	Font* font = node->GetStyleFont();
	int selectionX1 = GetBufferPixelWidth(node, shiftPosition, selectionStartPosition);
	int selectionX2 = GetBufferPixelWidth(node, shiftPosition, selectionStartPosition + selectionLength);

	Platform::input->HideMouse();
	context.surface->InvertRect(context, selectionX1 + node->anchor.x + LEFT_PADDING, node->anchor.y + 2, selectionX2 - selectionX1, font->glyphHeight);
	Platform::input->ShowMouse();
}

void TextFieldNode::RedrawModified(Node* node, int position)
{
	TextFieldNode::Data* data = static_cast<TextFieldNode::Data*>(node);
	Font* font = node->GetStyleFont();
	DrawContext context;
	uint8_t textColour = Platform::video->colourScheme.textColour;
	uint8_t clearColour = Platform::video->colourScheme.pageColour;

	int drawPosition = GetBufferPixelWidth(node, shiftPosition, position) + LEFT_PADDING;
	int clearWidth = node->size.x - 2 - drawPosition;
	drawPosition += node->anchor.x;

	App::Get().pageRenderer.GenerateDrawContext(context, node);
	int clipRight = node->anchor.x + node->size.x - 2 + context.drawOffsetX;
	if (context.clipRight > clipRight)
	{
		context.clipRight = clipRight;
	}

	Platform::input->HideMouse();
	context.surface->FillRect(context, drawPosition, node->anchor.y + 2, clearWidth, node->size.y - 4, clearColour);
	if (data->isPassword)
	{
		DrawPasswordString(context, font, data->buffer + position, drawPosition, node->anchor.y + 2, textColour);
	}
	else
	{
		context.surface->DrawString(context, font, data->buffer + position, drawPosition, node->anchor.y + 2, textColour, node->GetStyle().fontStyle);
	}
	DrawCursor(context, node);
	Platform::input->ShowMouse();
}

void TextFieldNode::ShiftIntoView(Node* node)
{
	TextFieldNode::Data* data = static_cast<TextFieldNode::Data*>(node);
	bool needsRedraw = false;

	if (cursorPosition < 0)
	{
		cursorPosition = 0;
	}

	if (cursorPosition < shiftPosition)
	{
		shiftPosition = cursorPosition;
		needsRedraw = true;
	}
	else
	{
		int cursorEnd = cursorPosition + composeLength;
		int cursorPixelPosition = GetBufferPixelWidth(node, shiftPosition, cursorEnd);

		// Keeps the cursor and the last character inside the border drawn around a focused field
		while (cursorPixelPosition > node->size.x - LEFT_PADDING - 3 && shiftPosition < cursorPosition)
		{
			int next = shiftPosition + Hangul::CharLength(data->buffer + shiftPosition);
			needsRedraw = true;
			cursorPixelPosition -= GetBufferPixelWidth(node, shiftPosition, next);
			shiftPosition = next;
		}
	}

	if (needsRedraw)
	{
		RedrawModified(node, shiftPosition);
	}
}

void TextFieldNode::DeleteSelectionContents(Node* node)
{
	TextFieldNode::Data* data = static_cast<TextFieldNode::Data*>(node);

	strcpy(data->buffer + selectionStartPosition, data->buffer + selectionStartPosition + selectionLength);
	cursorPosition = selectionStartPosition;
	selectionLength = 0;
	RedrawModified(node, cursorPosition);
}

void TextFieldNode::ClearSelection(Node* node)
{
	if (selectionLength > 0)
	{
		DrawContext context;
		App::Get().pageRenderer.GenerateDrawContext(context, node);

		DrawSelection(context, node);
		selectionLength = 0;
		DrawCursor(context, node);
	}
}

int TextFieldNode::PickPosition(Node* node, int x, int y)
{
	x -= node->anchor.x + LEFT_PADDING;
	int result = shiftPosition;

	TextFieldNode::Data* data = static_cast<TextFieldNode::Data*>(node);
	Font* font = node->GetStyleFont();

	while(x > 0)
	{
		if (!data->buffer[result])
		{
			break;
		}

		int length;
		int charWidth = font->GetCharWidth(data->buffer + result, length);

		if (data->isPassword)
		{
			x -= font->GetGlyphWidth(PASSWORD_CHARACTER);
		}
		else
		{
			x -= charWidth;
		}
		result += length;
	}

	return result;
}

bool TextFieldNode::HandleHangulKey(Node* node, InputButtonCode key)
{
	TextFieldNode::Data* data = static_cast<TextFieldNode::Data*>(node);

	if (key == KEYCODE_BACKSPACE)
	{
		// While composing, backspace takes off one jamo at a time
		if (!composer.Backspace())
		{
			return false;
		}
		// What is left can take a byte more than before (see Font.h), so in a full field take off more
		char remaining[4];
		int otherLength = (int)strlen(data->buffer) - composeLength;
		while (otherLength + composer.Encode(remaining) >= data->bufferSize)
		{
			composer.Backspace();
		}
		UpdateComposition(node, NULL, 0);
		return true;
	}

	// Like other Hangul input methods, only Shift picks the doubled jamo so undo Caps Lock
	if (((key >= 'a' && key <= 'z') || (key >= 'A' && key <= 'Z')) && Platform::input->IsCapsLockOn())
	{
		key ^= 0x20;
	}

	HangulInput previous = composer;
	char commit[4];
	int commitLength;

	if (!composer.AddKey(key, commit, commitLength))
	{
		return false;
	}

	if (selectionLength > 0)
	{
		DeleteSelectionContents(node);
	}

	char composing[4];
	int newLength = composer.Encode(composing);
	int len = (int)strlen(data->buffer);
	if (len - composeLength + commitLength + newLength >= data->bufferSize)
	{
		// No room, so drop the key
		composer = previous;
		return true;
	}

	UpdateComposition(node, commit, commitLength);
	return true;
}

void TextFieldNode::UpdateComposition(Node* node, const char* commit, int commitLength)
{
	TextFieldNode::Data* data = static_cast<TextFieldNode::Data*>(node);
	char composing[4];
	int newLength = composer.Encode(composing);
	int start = cursorPosition;
	char* tail = data->buffer + start + composeLength;

	memmove(data->buffer + start + commitLength + newLength, tail, strlen(tail) + 1);
	if (commitLength > 0)
	{
		memcpy(data->buffer + start, commit, commitLength);
	}
	memcpy(data->buffer + start + commitLength, composing, newLength);

	cursorPosition = start + commitLength;
	composeLength = newLength;

	// Clears from the old cursor onwards so the old cursor or composition block goes too
	RedrawModified(node, start);
	ShiftIntoView(node);
}

void TextFieldNode::CommitComposition(Node* node)
{
	if (composeLength > 0)
	{
		int start = cursorPosition;
		composer.Reset();
		cursorPosition += composeLength;
		composeLength = 0;
		RedrawModified(node, start);
		ShiftIntoView(node);
	}
}
