#include "Form.h"
#include "../Memory/Memory.h"
#include "../App.h"
#include "../Interface.h"
#include "Field.h"
#include "CheckBox.h"
#include "Select.h"

#include "../HTTP.h"
#include "../Hangul.h"

FormNode::Data* FormNode::Construct(Allocator& allocator)
{
	return allocator.Alloc<FormNode::Data>();
}

void FormNode::AppendParameter(char* address, const char* name, const char* value, int& numParams, size_t bufferLength)
{
	if (!name)
		return;

	// Hangul grows to up to nine characters a syllable, so a few fields can fill the address
	size_t length = strlen(address);
	if (length + strlen(name) + 3 > bufferLength)
		return;

	address[length++] = numParams == 0 ? '?' : '&';
	strcpy(address + length, name);
	strcat(address, "=");
	if (value)
	{
		// Form values are sent in the page's charset. Text without Hangul is copied as it is
		length = strlen(address);
		Hangul::PercentEncode(value, address + length, (int)(bufferLength - length), App::Get().parser.GetTextEncoding() == TextEncoding::EUC_KR);
	}
	numParams++;

}

void FormNode::BuildAddressParameterList(Node* node, char* address, int& numParams, size_t bufferLength)
{
	switch(node->type)
	{
		case Node::TextField:
		{
			TextFieldNode::Data* fieldData = static_cast<TextFieldNode::Data*>(node);

			if (fieldData->name && fieldData->buffer)
			{
				AppendParameter(address, fieldData->name, fieldData->buffer, numParams, bufferLength);
			}
		}
		break;
		case Node::CheckBox:
		{
			CheckBoxNode::Data* checkboxData = static_cast<CheckBoxNode::Data*>(node);

			if (checkboxData && checkboxData->isChecked && checkboxData->name && checkboxData->value)
			{
				AppendParameter(address, checkboxData->name, checkboxData->value, numParams, bufferLength);
			}
		}
		break;
		case Node::Select:
		{
			SelectNode::Data* selectData = static_cast<SelectNode::Data*>(node);

			if (selectData && selectData->selected)
			{
				AppendParameter(address, selectData->name, selectData->selected->text, numParams, bufferLength);
			}
		}
		break;
	}

	for (node = node->firstChild.Get(); node; node = node->next.Get())
	{
		BuildAddressParameterList(node, address, numParams, bufferLength);
	}
}

void FormNode::SubmitForm(Node* node)
{
	FormNode::Data* data = static_cast<FormNode::Data*>(node);
	App& app = App::Get();

	// Static as a POST reads its parameters from here after this has returned
	static URL address;
	address = app.ui.addressBarURL;
	if (data->action)
	{
		if (!strcmp(data->action, "download://"))
		{
			for (Node* child = node->firstChild.Get(); child; child = child->next.Get())
			{
				if(child->type == Node::TextField)
				{
					TextFieldNode::Data* fieldData = static_cast<TextFieldNode::Data*>(child);
					if (!strcmp(fieldData->name, "path"))
					{
						App::Get().BeginFileDownload(fieldData->buffer);
					}
				}
			}
			return;
		}
		else if (!strcmp(data->action, "cancel://"))
		{
			App::Get().CancelFileDownload();
			return;
		}
		address = URL::GenerateFromRelative(app.ui.addressBarURL.url, data->action);
	}
	int numParams = 0;

	// Remove anything after existing ?
	char* questionMark = strstr(address.url, "?");
	if (questionMark)
	{
		*questionMark = '\0';
	}

	char* paramStart = address.url + strlen(address.url);

	BuildAddressParameterList(node, address.url, numParams, MAX_URL_LENGTH);

	// Replace any spaces with +
	for (char* p = paramStart; *p; p++)
	{
		if (*p == ' ')
		{
			*p = '+';
		}
	}

	if (data->method == FormNode::Data::Post)
	{
		static HTTPOptions postOptions;

		postOptions.contentData = numParams ? paramStart + 1 : paramStart;
		postOptions.keepAlive = false;
		postOptions.headerParams = NULL;
		postOptions.postContentType = "application/x-www-form-urlencoded";

		// Remove '?' from URL as params are passed as part of the POST request
		*paramStart = '\0';

		app.OpenURL(HTTPRequest::Post, URL::GenerateFromRelative(app.page.pageURL.url, address.url).url, &postOptions);
	}
	else
	{
		app.OpenURL(HTTPRequest::Get, URL::GenerateFromRelative(app.page.pageURL.url, address.url).url);
	}

}

void FormNode::OnSubmitButtonPressed(Node* node)
{
	Node* formNode = node->FindParentOfType(Node::Form);
	if (formNode)
	{
		SubmitForm(formNode);
	}
}
